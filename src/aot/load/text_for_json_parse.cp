// Source: bun-v1.5.0 src/aot/load/text_for_json_parse.rs | Eco: standalone

pub fn is_taken_by_json_parse(allocator: std.mem.Allocator, text: []const u8): bool! {
    let reader = JsonReader{ text: text, at: 0 };
    let open = std.array_list.Managed(u8).init(allocator);
    defer open.deinit();

    while (true) {
        reader.skip_blanks();
        let is_read = false;
        if (ch := reader.take()) {
            switch (ch) {
                '{' => {
                    if (reader.skip_blanks_and_take('}')) {
                        is_read = true;
                    } else {
                        open.append('}')?;
                        if (reader.read_key()) continue;
                        is_read = false;
                    }
                },
                '[' => {
                    if (reader.skip_blanks_and_take(']')) {
                        is_read = true;
                    } else {
                        open.append(']')?;
                        continue;
                    }
                },
                '"' => is_read = reader.read_rest_of_string(),
                '-' => {
                    if (first := reader.take()) {
                        if (first >= '0' && first <= '9') {
                            is_read = reader.read_rest_of_number(first);
                        }
                    }
                },
                '0'..='9' => is_read = reader.read_rest_of_number(ch),
                't' => is_read = reader.take_all("rue"),
                'f' => is_read = reader.take_all("alse"),
                'n' => is_read = reader.take_all("ull"),
                else => is_read = false,
            }
        }
        if (!is_read) return false;

        while (true) {
            reader.skip_blanks();
            if (open.items.len == 0) {
                return reader.at == text.len;
            }
            const end_byte = open.items[open.items.len - 1];
            const next_byte = reader.take() ?? return false;
            if (next_byte == end_byte) {
                * = open.pop();
            } else if (next_byte == ',' && end_byte == ']') {
                break;
            } else if (next_byte == ',' && reader.read_key()) {
                break;
            } else {
                return false;
            }
        }
    }
}

struct JsonReader {
    text: []const u8,
    at: usize,

    fn peek(): u8? {
        if (_.at < _.text.len) return _.text[_.at];
        return null;
    }

    fn take(*_): u8? {
        const byte = _.peek() ?? return null;
        _.at += 1;
        return byte;
    }

    fn take_byte(*_, expected: u8): bool {
        if (b := _.peek()) {
            if (b == expected) {
                _.at += 1;
                return true;
            }
        }
        return false;
    }

    fn take_digit(*_): bool {
        if (b := _.peek()) {
            if (b >= '0' && b <= '9') {
                _.at += 1;
                return true;
            }
        }
        return false;
    }

    fn take_hex_digit(*_): bool {
        if (b := _.peek()) {
            if ((b >= '0' && b <= '9') || (b >= 'a' && b <= 'f') || (b >= 'A' && b <= 'F')) {
                _.at += 1;
                return true;
            }
        }
        return false;
    }

    fn take_all(*_, bytes: []const u8): bool {
        if (std.mem.startsWith(u8, _.text[_.at..], bytes)) {
            _.at += bytes.len;
            return true;
        }
        return false;
    }

    fn take_digits(*_): bool {
        const start = _.at;
        while (_.take_digit()) {}
        return _.at > start;
    }

    fn skip_blanks(*_) {
        while (b := _.peek()) {
            if (b == ' ' || b == '\t' || b == '\n' || b == '\r') {
                _.at += 1;
            } else {
                break;
            }
        }
    }

    fn skip_blanks_and_take(*_, byte: u8): bool {
        _.skip_blanks();
        return _.take_byte(byte);
    }

    fn read_key(*_): bool {
        return _.skip_blanks_and_take('"') &&
            _.read_rest_of_string() &&
            _.skip_blanks_and_take(':');
    }

    fn read_rest_of_string(*_): bool {
        while (true) {
            const b = _.take() ?? return false;
            switch (b) {
                '"' => return true,
                '\\' => {
                    const esc = _.take() ?? return false;
                    switch (esc) {
                        '"', '\\', '/', 'b', 'f', 'n', 'r', 't' => {},
                        'u' => {
                            let i: usize = 0;
                            while (i < 4) : (i += 1) {
                                if (!_.take_hex_digit()) return false;
                            }
                        },
                        else => return false,
                    }
                },
                0x20..=0xFF => {},
                else => return false,
            }
        }
    }

    fn read_rest_of_number(*_, first: u8): bool {
        if (first != '0') {
            * = _.take_digits();
        }
        if (_.take_byte('.') && !_.take_digits()) {
            return false;
        }
        if (_.take_byte('e') || _.take_byte('E')) {
            * = _.take_byte('+') || _.take_byte('-');
            return _.take_digits();
        }
        return true;
    }
}
