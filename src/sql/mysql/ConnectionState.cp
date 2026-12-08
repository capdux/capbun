pub enum ConnectionState {
    disconnected,
    connecting,
    handshaking,
    authenticating,
    authentication_awaiting_pk,
    session_setup,
    connected,
    failed,
}
