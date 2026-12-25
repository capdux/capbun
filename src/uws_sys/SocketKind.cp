// Source: bun-v1.5.0 src/uws_sys/SocketKind.rs | Eco: standalone
export enum SocketKind : u8 {
    invalid = 0,
    dynamic,

    bun_socket_tcp,
    bun_socket_tls,
    bun_listener_tcp,
    bun_listener_tls,

    http_client,
    http_client_tls,

    ws_client_upgrade,
    ws_client_upgrade_tls,
    ws_client,
    ws_client_tls,

    postgres,
    postgres_tls,
    mysql,
    mysql_tls,
    valkey,
    valkey_tls,

    spawn_ipc,

    uws_http,
    uws_http_tls,
    uws_ws,
    uws_ws_tls,

    static fn fromU8(v: u8): SocketKind {
        return switch (v) {
            0 => .invalid,
            1 => .dynamic,
            2 => .bun_socket_tcp,
            3 => .bun_socket_tls,
            4 => .bun_listener_tcp,
            5 => .bun_listener_tls,
            6 => .http_client,
            7 => .http_client_tls,
            8 => .ws_client_upgrade,
            9 => .ws_client_upgrade_tls,
            10 => .ws_client,
            11 => .ws_client_tls,
            12 => .postgres,
            13 => .postgres_tls,
            14 => .mysql,
            15 => .mysql_tls,
            16 => .valkey,
            17 => .valkey_tls,
            18 => .spawn_ipc,
            19 => .uws_http,
            20 => .uws_http_tls,
            21 => .uws_ws,
            22 => .uws_ws_tls,
            else => unreachable,
        };
    }

    fn isTLS(): bool {
        return switch (_) {
            .bun_socket_tls,
            .bun_listener_tls,
            .http_client_tls,
            .ws_client_upgrade_tls,
            .ws_client_tls,
            .postgres_tls,
            .mysql_tls,
            .valkey_tls,
            .uws_http_tls,
            .uws_ws_tls => true,
            else => false,
        };
    }
}

export const BUN_SOCKET_KIND_DYNAMIC: u8 = @intFromEnum(SocketKind.dynamic);
export const BUN_SOCKET_KIND_BUN_SOCKET_TCP: u8 = @intFromEnum(SocketKind.bun_socket_tcp);
export const BUN_SOCKET_KIND_BUN_SOCKET_TLS: u8 = @intFromEnum(SocketKind.bun_socket_tls);
export const BUN_SOCKET_KIND_UWS_HTTP: u8 = @intFromEnum(SocketKind.uws_http);
export const BUN_SOCKET_KIND_UWS_HTTP_TLS: u8 = @intFromEnum(SocketKind.uws_http_tls);
export const BUN_SOCKET_KIND_UWS_WS: u8 = @intFromEnum(SocketKind.uws_ws);
export const BUN_SOCKET_KIND_UWS_WS_TLS: u8 = @intFromEnum(SocketKind.uws_ws_tls);
