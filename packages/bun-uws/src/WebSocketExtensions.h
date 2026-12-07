/*
 * Authored by Alex Hultman, 2018-2021.
 * Intellectual property of third-party.

 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at

 *     http://www.apache.org/licenses/LICENSE-2.0

 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef UWS_WEBSOCKETEXTENSIONS_H
#define UWS_WEBSOCKETEXTENSIONS_H

/* There is a new, huge bug scenario that needs to be fixed:
 * pub/sub does not support being in DEDICATED_COMPRESSOR-mode while having
 * some clients downgraded to SHARED_COMPRESSOR - we cannot allow the client to
 * demand a downgrade to SHARED_COMPRESSOR (yet) until we fix that scenario in pub/sub */
#define UWS_ALLOW_SHARED_AND_DEDICATED_COMPRESSOR_MIX

/* We forbid negotiating 8 windowBits since Zlib has a bug with this */
#define UWS_ALLOW_8_WINDOW_BITS

#include <algorithm>
#include <climits>
#include <string>
#include <string_view>
#include <tuple>

namespace uWS {

enum ExtensionTokens {
    /* Standard permessage-deflate tokens */
    TOK_PERMESSAGE_DEFLATE = 1838,
    TOK_SERVER_NO_CONTEXT_TAKEOVER = 2807,
    TOK_CLIENT_NO_CONTEXT_TAKEOVER = 2783,
    TOK_SERVER_MAX_WINDOW_BITS = 2372,
    TOK_CLIENT_MAX_WINDOW_BITS = 2348,
    /* Non-standard alias for Safari */
    TOK_X_WEBKIT_DEFLATE_FRAME = 2149,
    TOK_NO_CONTEXT_TAKEOVER = 2049,
    TOK_MAX_WINDOW_BITS = 1614

};

struct ExtensionsParser {
private:
    static inline std::string_view trimOWS(std::string_view sv) {
        while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t')) {
            sv.remove_prefix(1);
        }
        while (!sv.empty() && (sv.back() == ' ' || sv.back() == '\t')) {
            sv.remove_suffix(1);
        }
        return sv;
    }

    static inline int parseWindowBits(std::string_view val) {
        if (val.size() >= 2 && val.front() == '"' && val.back() == '"') {
            val = val.substr(1, val.size() - 2);
        }
        if (val.size() == 1) {
            if (val[0] == '8' || val[0] == '9') {
                return val[0] - '0';
            }
            return 0;
        }
        if (val.size() == 2 && val[0] == '1' && val[1] >= '0' && val[1] <= '5') {
            return 10 + (val[1] - '0');
        }
        return 0;
    }

    void reset() {
        perMessageDeflate = false;
        serverNoContextTakeover = false;
        clientNoContextTakeover = false;
        serverMaxWindowBits = 0;
        clientMaxWindowBits = 0;
    }

public:
    /* Standard */
    bool perMessageDeflate = false;
    bool serverNoContextTakeover = false;
    bool clientNoContextTakeover = false;
    int serverMaxWindowBits = 0;
    int clientMaxWindowBits = 0;

    /* Non-standard Safari (kept for ABI/field compatibility; no longer negotiated) */
    bool xWebKitDeflateFrame = false;
    bool noContextTakeover = false;
    int maxWindowBits = 0;

    ExtensionsParser() = default;

    bool parseOffer(std::string_view offer) {
        reset();

        size_t semi = offer.find(';');
        std::string_view name = trimOWS(semi == std::string_view::npos ? offer : offer.substr(0, semi));
        if (name != "permessage-deflate") {
            return false;
        }

        while (semi != std::string_view::npos) {
            size_t start = semi + 1;
            semi = offer.find(';', start);
            std::string_view seg = trimOWS(semi == std::string_view::npos ? offer.substr(start) : offer.substr(start, semi - start));
            if (seg.empty()) {
                reset();
                return false;
            }

            size_t eq = seg.find('=');
            if (eq == std::string_view::npos) {
                if (seg == "server_no_context_takeover") {
                    if (serverNoContextTakeover) {
                        reset();
                        return false;
                    }
                    serverNoContextTakeover = true;
                } else if (seg == "client_no_context_takeover") {
                    if (clientNoContextTakeover) {
                        reset();
                        return false;
                    }
                    clientNoContextTakeover = true;
                } else if (seg == "client_max_window_bits") {
                    if (clientMaxWindowBits != 0) {
                        reset();
                        return false;
                    }
                    clientMaxWindowBits = 1;
                } else {
                    reset();
                    return false;
                }
            } else {
                std::string_view param = seg.substr(0, eq);
                std::string_view val = seg.substr(eq + 1);
                if (param.empty() || val.empty() || param.back() == ' ' || param.back() == '\t' || val.front() == ' ' || val.front() == '\t') {
                    reset();
                    return false;
                }
                int bits = parseWindowBits(val);
                if (bits == 0) {
                    reset();
                    return false;
                }
                if (param == "server_max_window_bits") {
                    if (serverMaxWindowBits != 0) {
                        reset();
                        return false;
                    }
                    serverMaxWindowBits = bits;
                } else if (param == "client_max_window_bits") {
                    if (clientMaxWindowBits != 0) {
                        reset();
                        return false;
                    }
                    clientMaxWindowBits = bits;
                } else {
                    reset();
                    return false;
                }
            }
        }

        perMessageDeflate = true;
        return true;
    }

    ExtensionsParser(const char *data, size_t length) {
        std::string_view input(data, length);
        size_t pos = 0;
        while (pos <= input.size()) {
            size_t comma = input.find(',', pos);
            std::string_view singleOffer = (comma == std::string_view::npos) ? input.substr(pos) : input.substr(pos, comma - pos);
            if (parseOffer(singleOffer)) {
                return;
            }
            if (comma == std::string_view::npos) {
                break;
            }
            pos = comma + 1;
        }
    }
};

/* Takes what we (the server) wants, returns what we got */
static inline std::tuple<bool, int, int, std::string_view> negotiateCompression(bool wantCompression, int wantedCompressionWindow, int wantedInflationWindow, std::string_view offer) {

    /* If we don't want compression then we are done here */
    if (!wantCompression) {
        return {false, 0, 0, ""};
    }

    static thread_local std::string response;
    response.clear();

    ExtensionsParser ep;
    size_t pos = 0;
    while (pos <= offer.size()) {
        size_t comma = offer.find(',', pos);
        std::string_view singleOffer = (comma == std::string_view::npos) ? offer.substr(pos) : offer.substr(pos, comma - pos);

        if (ep.parseOffer(singleOffer)) {
            int compressionWindow = wantedCompressionWindow;
            int inflationWindow = wantedInflationWindow;

            if (ep.clientNoContextTakeover) {
                inflationWindow = 0;
            } else if (ep.clientMaxWindowBits && ep.clientMaxWindowBits != 1) {
                inflationWindow = std::min<int>(ep.clientMaxWindowBits, inflationWindow);
            }

            bool validOffer = true;
            if (ep.serverNoContextTakeover) {
                if (ep.serverMaxWindowBits && ep.serverMaxWindowBits < 15) {
                    validOffer = false;
                } else {
                    compressionWindow = 0;
                }
            } else {
                if (wantedCompressionWindow == 0 && ep.serverMaxWindowBits && ep.serverMaxWindowBits < 15) {
                    validOffer = false;
                } else if (ep.serverMaxWindowBits) {
                    compressionWindow = std::min<int>(ep.serverMaxWindowBits, compressionWindow);
                }
            }

            if (validOffer) {
                /* A final sanity check (this check does not actually catch too high values!) */
                if ((compressionWindow && compressionWindow < 8) || compressionWindow > 15 || (inflationWindow && inflationWindow < 8) || inflationWindow > 15) {
                    return {false, 0, 0, ""};
                }

                response = "permessage-deflate";

                /* Whatever we have now, write */
                if (inflationWindow < 15) {
                    if (!inflationWindow || !ep.clientMaxWindowBits) {
                        response += "; client_no_context_takeover";
                        inflationWindow = 0;
                    } else {
                        response += "; client_max_window_bits=" + std::to_string(inflationWindow);
                    }
                }

                /* Whatever we have now, write */
                if (!compressionWindow) {
                    response += "; server_no_context_takeover";
                    if (ep.serverMaxWindowBits == 15) {
                        response += "; server_max_window_bits=15";
                    }
                } else if (compressionWindow < 15) {
                    response += "; server_max_window_bits=" + std::to_string(compressionWindow);
                } else if (ep.serverMaxWindowBits == 15) {
                    response += "; server_max_window_bits=15";
                }

                return {true, compressionWindow, inflationWindow, response};
            }
        }

        if (comma == std::string_view::npos) {
            break;
        }
        pos = comma + 1;
    }

    return {false, 0, 0, ""};
}

}

#endif // UWS_WEBSOCKETEXTENSIONS_H
