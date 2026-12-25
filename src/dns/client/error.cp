// Source: bun-v1.5.0 src/dns/client/error.rs | Eco: standalone
//! The values are the `errno` of the errors of `Bun.dns`.

pub enum DnsFault: i32 {
    ENODATA = 1,
    EFORMERR = 2,
    ESERVFAIL = 3,
    ENOTFOUND = 4,
    ENOTIMP = 5,
    EREFUSED = 6,
    EBADQUERY = 7,
    EBADNAME = 8,
    EBADFAMILY = 9,
    EBADRESP = 10,
    ECONNREFUSED = 11,
    ETIMEOUT = 12,
    ENOMEM = 15,
    EDESTRUCTION = 16,
    EBADSTR = 17,
    EBADFLAGS = 18,
    EBADHINTS = 20,
    ECANCELLED = 24,
    ESERVICE = 25,
    ENOSERVER = 26,
    /// `UV_EAI_AGAIN`
    EAI_AGAIN = -3001,

    fn code(): []const u8 {
        return switch (_) {
            .ENODATA => "DNS_ENODATA",
            .ENOTFOUND => "DNS_ENOTFOUND",
            .EFORMERR => "DNS_EFORMERR",
            .ESERVFAIL => "DNS_ESERVFAIL",
            .ENOTIMP => "DNS_ENOTIMP",
            .EREFUSED => "DNS_EREFUSED",
            .EBADQUERY => "DNS_EBADQUERY",
            .EBADNAME => "DNS_EBADNAME",
            .EBADFAMILY => "DNS_EBADFAMILY",
            .EBADRESP => "DNS_EBADRESP",
            .ECONNREFUSED => "DNS_ECONNREFUSED",
            .ETIMEOUT => "DNS_ETIMEOUT",
            .ENOMEM => "DNS_ENOMEM",
            .EDESTRUCTION => "DNS_EDESTRUCTION",
            .EBADSTR => "DNS_EBADSTR",
            .EBADFLAGS => "DNS_EBADFLAGS",
            .EBADHINTS => "DNS_EBADHINTS",
            .ECANCELLED => "DNS_ECANCELLED",
            .ESERVICE => "DNS_ESERVICE",
            .ENOSERVER => "DNS_ENOSERVER",
            .EAI_AGAIN => "DNS_EAI_AGAIN",
        };
    }
}
