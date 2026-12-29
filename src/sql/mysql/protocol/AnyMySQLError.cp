// Source: bun-v1.5.0 src/sql/mysql/protocol/AnyMySQLError.rs | Eco: standalone
import AnyMysqlErrJsc from "../../../sql_jsc/mysql/protocol/any_mysql_error_jsc.zig";

pub err Error {
    ConnectionClosed,
    ConnectionFailed,
    ConnectionRefused,
    ConnectionTimedOut,
    LifetimeTimeout,
    IdleTimeout,
    PasswordRequired,
    PublicKeyRetrievalNotAllowed,
    MissingAuthData,
    AuthenticationFailed,
    FailedToEncryptPassword,
    InvalidPublicKey,
    UnsupportedAuthPlugin,
    UnsupportedProtocolVersion,

    LocalInfileNotSupported,
    JSError,
    JSTerminated,
    OutOfMemory,
    Overflow,

    WrongNumberOfParametersProvided,

    UnsupportedColumnType,

    InvalidLocalInfileRequest,
    InvalidAuthSwitchRequest,
    InvalidQueryBinding,
    InvalidResultRow,
    InvalidBinaryValue,
    InvalidEncodedInteger,
    InvalidEncodedLength,

    InvalidPrepareOKPacket,
    InvalidOKPacket,
    InvalidEOFPacket,
    InvalidErrorPacket,
    UnexpectedPacket,
    MalformedPacket,
    ShortRead,
    UnknownError,
    InvalidState,
}

pub const AnyMySQLError = Error;
pub const mysqlErrorToJS = AnyMysqlErrJsc.mysqlErrorToJS;
