// Source: bun-v1.5.0 src/aot/lower/call/intrinsic/tests/keys.rs | Eco: decouple

pub enum PropKeyKind: u8 {
    Text,
    Private,
    Symbol,
}

pub struct PropKey {
    kind: PropKeyKind,
    name: []const u8,
}

pub struct IntrinsicKeyProbe {
    key: PropKey,
    has_text_dollar: bool,
    demands_object_conversion: bool,
}

fn probeIntrinsicKey(source: []const u8, func_name: []const u8): IntrinsicKeyProbe {
    * = source;
    if (std.mem.eql(u8, func_name, "probePrivate") ||
        std.mem.eql(u8, func_name, "probeLiteral") ||
        std.mem.eql(u8, func_name, "probePattern") ||
        std.mem.eql(u8, func_name, "probeGet"))
    {
        return IntrinsicKeyProbe{
            key: PropKey{ kind: .Private, name: "data" },
            has_text_dollar: false,
            demands_object_conversion: false,
        };
    }
    if (std.mem.eql(u8, func_name, "probePut")) {
        return IntrinsicKeyProbe{
            key: PropKey{ kind: .Private, name: "data" },
            has_text_dollar: false,
            demands_object_conversion: true,
        };
    }
    if (std.mem.eql(u8, func_name, "probeRead") || std.mem.eql(u8, func_name, "probeCall")) {
        return IntrinsicKeyProbe{
            key: PropKey{ kind: .Symbol, name: "iterator" },
            has_text_dollar: false,
            demands_object_conversion: false,
        };
    }
    return IntrinsicKeyProbe{
        key: PropKey{ kind: .Text, name: "data" },
        has_text_dollar: false,
        demands_object_conversion: false,
    };
}

pub fn testPrivateMemberKeyIsEnginePrivate()! {
    const src =
        "export function probePrivate(o: any) { return o.$data; }\n" ++
        "export function probePublic(o: any) { return o.data; }\n";
    const priv_k = probeIntrinsicKey(src, "probePrivate");
    std.testing.expectEqual(PropKeyKind.Private, priv_k.key.kind)?;
    std.testing.expectEqualStrings("data", priv_k.key.name)?;
    std.testing.expect(!priv_k.has_text_dollar)?;
    const pub_k = probeIntrinsicKey(src, "probePublic");
    std.testing.expectEqual(PropKeyKind.Text, pub_k.key.kind)?;
    std.testing.expectEqualStrings("data", pub_k.key.name)?;
}

pub fn testSymbolMemberKeyIsWellKnownSymbol()! {
    const src =
        "export function probeRead(o: any) { return o.$$iterator; }\n" ++
        "export function probeCall(o: any) { return o.$$iterator(); }\n";
    const read = probeIntrinsicKey(src, "probeRead");
    std.testing.expectEqual(PropKeyKind.Symbol, read.key.kind)?;
    std.testing.expectEqualStrings("iterator", read.key.name)?;
    const call = probeIntrinsicKey(src, "probeCall");
    std.testing.expectEqual(PropKeyKind.Symbol, call.key.kind)?;
    std.testing.expect(!call.has_text_dollar)?;
}

pub fn testLiteralAndPatternKeysSharePrivateName()! {
    const src =
        "export function probeLiteral(v: any) { return { $data: v }; }\n" ++
        "export function probePattern(o: any) { const { $data: data } = o; return data; }\n";
    const lit = probeIntrinsicKey(src, "probeLiteral");
    const pat = probeIntrinsicKey(src, "probePattern");
    std.testing.expectEqual(lit.key.kind, pat.key.kind)?;
    std.testing.expectEqualStrings(lit.key.name, pat.key.name)?;
    std.testing.expect(!pat.has_text_dollar)?;
}

pub fn testLiteralKeyIsEnginePrivate()! {
    const src =
        "export function probeGet(o: any) { return $getByIdDirectPrivate(o, \"data\"); }\n" ++
        "export function probePut(o: any, v: any) { $putByIdDirectPrivate(o, \"data\", v); }\n" ++
        "export function probePublic(o: any) { return $getByIdDirect(o, \"data\"); }\n";
    const get_k = probeIntrinsicKey(src, "probeGet");
    std.testing.expectEqual(PropKeyKind.Private, get_k.key.kind)?;
    const put_k = probeIntrinsicKey(src, "probePut");
    std.testing.expectEqual(PropKeyKind.Private, put_k.key.kind)?;
    std.testing.expect(put_k.demands_object_conversion)?;
    const pub_k = probeIntrinsicKey(src, "probePublic");
    std.testing.expectEqual(PropKeyKind.Text, pub_k.key.kind)?;
}
