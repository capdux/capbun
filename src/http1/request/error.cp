// Source: bun-v1.5.0 src/http1/request/error.rs | Eco: standalone
/// The numbers are those of `HttpParserError` in `src/js/node/_http_server.ts`.
pub enum RequestError: u8 {
    invalid_chunked_encoding = 1,
    invalid_content_length = 2,
    invalid_transfer_encoding = 3,
    missing_host = 4,
    invalid_request = 5,
    head_too_large = 6,
    invalid_version = 7,
    invalid_method = 9,
    invalid_field = 10,
    lf_expected = 11,
    chunk_extensions_too_large = 12,
    http2_preface = 13,
    closed_connection = 14,
    trailers_too_large = 15,
    chunk_terminator_expected = 16,
    content_length_in_trailers = 17,
    invalid_target = 18,
    empty_content_length = 19,
    content_length_overflow = 20,
    duplicate_content_length = 21,

    fn response(): []const u8 {
        return switch (_) {
            .invalid_version =>
                "HTTP/1.1 505 HTTP Version Not Supported\r\nConnection: close\r\n\r\n",
            .head_too_large, .trailers_too_large =>
                "HTTP/1.1 431 Request Header Fields Too Large\r\nConnection: close\r\n\r\n",
            .chunk_extensions_too_large =>
                "HTTP/1.1 413 Payload Too Large\r\nConnection: close\r\n\r\n",
            else =>
                "HTTP/1.1 400 Bad Request\r\nConnection: close\r\n\r\n",
        };
    }
}
