#include "root.h"

namespace WebCore {

enum SinkID : uint8_t {
    ArrayBufferSink = 0,
    TextSink = 1,
    FileSink = 2,
    HTMLRewriterSink = 3,
    HTTPResponseSink = 4,
    HTTPSResponseSink = 5,
    NetworkSink = 6,
    FetchRequestBodySink = 7,
    H3ResponseSink = 8,
    H2ResponseSink = 9,

};
static constexpr unsigned numberOfSinkIDs
    = 10;

}
