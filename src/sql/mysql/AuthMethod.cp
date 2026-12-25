// Source: bun-v1.5.0 src/sql/mysql/AuthMethod.rs | Eco: standalone
import Auth from "./protocol/Auth.zig";
import bun from "bun";

const AuthMethodMap = bun.ComptimeEnumMap(AuthMethod);

pub enum AuthMethod {
    mysql_native_password,
    caching_sha2_password,
    sha256_password,

    pub fn scramble(password: []const u8, auth_data: []const u8, buf: *[32]u8): ([]u8)! {
        if (password.len == 0) {
            let empty: [0]u8 = undefined;
            return empty[0..0];
        }
        const len = _.scrambleLength();
        switch (_) {
            .mysql_native_password => @memcpy(buf[0..len], &(Auth.mysql_native_password.scramble(password, auth_data)?)),
            .caching_sha2_password => @memcpy(buf[0..len], &(Auth.caching_sha2_password.scramble(password, auth_data)?)),
            .sha256_password => @memcpy(buf[0..len], &(Auth.caching_sha2_password.scramble(password, auth_data)?)),
        }
        return buf[0..len];
    }

    pub fn scrambleLength(): usize {
        return switch (_) {
            .mysql_native_password => 20,
            .caching_sha2_password => 32,
            .sha256_password => 32,
        };
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .mysql_native_password => "mysql_native_password",
            .caching_sha2_password => "caching_sha2_password",
            .sha256_password => "sha256_password",
        };
    }

    const Map = AuthMethodMap;
    pub const fromString = Map.get;
}
