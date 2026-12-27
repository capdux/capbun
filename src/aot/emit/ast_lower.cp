// AOT Phase 2G: Direct JS/TS entry source -> AOT Wire IR lowerer.
// Emits a single-block module body into dynamic Bytes, Strings, PropertyKeys, and Code tables.

import wire_records from "./wire_records.cp";

pub const StringEntry = struct {
    offset: u32,
    len: u32,
    name_class: u32,
    builtin_name: u32,
};

pub const LocalBinding = struct {
    name: []const u8,
    val_id: u32,
};

pub const LoweredModule = struct {
    allocator: std.mem.Allocator,
    bytes: std.array_list.Managed(u8),
    strings: std.array_list.Managed(StringEntry),
    prop_keys: std.array_list.Managed(u32),
    code: std.array_list.Managed(u32),
    locals: std.array_list.Managed(LocalBinding),
    next_val: u32,
    inst_count: u32,
    global_this_val: u32,
    has_return: bool,
    return_val: u32,
    source: []const u8,
    pos: usize,

    static fn init(allocator: std.mem.Allocator, source: []const u8): LoweredModule {
        return LoweredModule{
            allocator: allocator,
            bytes: std.array_list.Managed(u8).init(allocator),
            strings: std.array_list.Managed(StringEntry).init(allocator),
            prop_keys: std.array_list.Managed(u32).init(allocator),
            code: std.array_list.Managed(u32).init(allocator),
            locals: std.array_list.Managed(LocalBinding).init(allocator),
            next_val: 0,
            inst_count: 0,
            global_this_val: wire_records.NONE,
            has_return: false,
            return_val: 0,
            source: source,
            pos: 0,
        };
    }

    ~init() {
        _.bytes.deinit();
        _.strings.deinit();
        _.prop_keys.deinit();
        _.code.deinit();
        _.locals.deinit();
    }

    fn stringSlice(idx: u32): []const u8 {
        const entry = _.strings.items[@as(usize, idx)];
        const start = @as(usize, entry.offset);
        return _.bytes.items[start .. start + @as(usize, entry.len)];
    }

    fn internString(*_, text: []const u8): u32! {
        let i: usize = 0;
        while (i < _.strings.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.stringSlice(@as(u32, @intCast(i))), text)) {
                return @as(u32, @intCast(i));
            }
        }
        const offset = @as(u32, @intCast(_.bytes.items.len));
        _.bytes.appendSlice(text)?;
        const sid = @as(u32, @intCast(_.strings.items.len));
        const builtin_id = lookupBuiltinName(text);
        _.strings.append(StringEntry{
            offset: offset,
            len: @as(u32, @intCast(text.len)),
            name_class: 0,
            builtin_name: builtin_id,
        })?;
        return sid;
    }

    fn internOwnedString(*_, text: []const u8): u32! {
        return _.internString(text);
    }

    fn internPropKey(*_, name: []const u8): u32! {
        const sid = _.internString(name)?;
        let i: usize = 0;
        while (i < _.prop_keys.items.len) : (i += 1) {
            if (_.prop_keys.items[i] == sid) {
                return @as(u32, @intCast(i));
            }
        }
        const pk_id = @as(u32, @intCast(_.prop_keys.items.len));
        _.prop_keys.append(sid)?;
        return pk_id;
    }

    fn emitWord(*_, w: u32)! {
        _.code.append(w)?;
    }

    fn beginInst(*_, opcode: u32, pos_word: u32): u32! {
        const id = _.next_val;
        _.next_val += 1;
        _.inst_count += 1;
        _.emitWord(opcode)?;
        _.emitWord(pos_word)?;
        return id;
    }

    fn emitUndefined(*_): u32! {
        return _.beginInst(wire_records.OPCODE_UNDEFINED, wire_records.NONE);
    }

    fn emitNull(*_): u32! {
        return _.beginInst(wire_records.OPCODE_NULL, wire_records.NONE);
    }

    fn emitBoolean(*_, val: bool): u32! {
        const id = _.beginInst(wire_records.OPCODE_BOOLEAN, wire_records.NONE)?;
        _.emitWord(if (val) 1 else 0)?;
        return id;
    }

    fn emitInteger(*_, val: i64): u32! {
        const bits = @as(u64, @bitCast(val));
        const id = _.beginInst(wire_records.OPCODE_INTEGER, wire_records.NONE)?;
        _.emitWord(@as(u32, @truncate(bits)))?;
        _.emitWord(@as(u32, @truncate(bits >> 32)))?;
        return id;
    }

    fn emitDouble(*_, val: f64): u32! {
        const bits = @as(u64, @bitCast(val));
        const id = _.beginInst(wire_records.OPCODE_DOUBLE, wire_records.NONE)?;
        _.emitWord(@as(u32, @truncate(bits)))?;
        _.emitWord(@as(u32, @truncate(bits >> 32)))?;
        return id;
    }

    fn emitString(*_, text: []const u8): u32! {
        const sid = _.internOwnedString(text)?;
        const id = _.beginInst(wire_records.OPCODE_STRING, wire_records.NONE)?;
        _.emitWord(sid)?;
        return id;
    }

    fn emitGlobalThis(*_): u32! {
        if (_.global_this_val != wire_records.NONE) {
            return _.global_this_val;
        }
        const id = _.beginInst(wire_records.OPCODE_BUILTIN, wire_records.NONE)?;
        _.emitWord(0)?;
        _.emitWord(wire_records.BUILTIN_GLOBAL_THIS)?;
        _.global_this_val = id;
        return id;
    }

    fn emitPropGet(*_, obj: u32, key_id: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_PROP_GET, 0)?;
        _.emitWord(0)?;
        _.emitWord(obj)?;
        _.emitWord(key_id)?;
        return id;
    }

    fn emitBinary(*_, opcode: u32, pos_word: u32, lhs: u32, rhs: u32): u32! {
        * = pos_word;
        const id = _.beginInst(opcode, 0)?;
        _.emitWord(lhs)?;
        _.emitWord(rhs)?;
        return id;
    }

    fn emitUnary(*_, opcode: u32, pos_word: u32, operand: u32): u32! {
        * = pos_word;
        const id = _.beginInst(opcode, 0)?;
        _.emitWord(operand)?;
        return id;
    }

    fn emitCall(*_, callee: u32, this_val: u32, args: []const u32, callee_key: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_CALL, 0)?;
        _.emitWord(0)?;
        _.emitWord(callee)?;
        _.emitWord(this_val)?;
        _.emitWord(@as(u32, @intCast(args.len)))?;
        for (arg of args) {
            _.emitWord(arg)?;
        }
        _.emitWord(callee_key)?;
        _.emitWord(wire_records.NONE)?;
        _.emitWord(wire_records.NONE)?;
        _.emitWord(wire_records.NONE)?;
        _.emitWord(wire_records.NONE)?;
        return id;
    }

    fn findLocal(name: []const u8): u32? {
        let i = _.locals.items.len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.locals.items[i].name, name)) {
                return _.locals.items[i].val_id;
            }
        }
        return null;
    }

    fn setLocal(*_, name: []const u8, val_id: u32)! {
        let i = _.locals.items.len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.locals.items[i].name, name)) {
                _.locals.items[i].val_id = val_id;
                return;
            }
        }
        _.locals.append(LocalBinding{ name: name, val_id: val_id })?;
    }

    fn atEnd(): bool {
        return _.pos >= _.source.len;
    }

    fn peek(): u8 {
        if (_.pos >= _.source.len) return 0;
        return _.source[_.pos];
    }

    fn peekAt(offset: usize): u8 {
        const idx = _.pos + offset;
        if (idx >= _.source.len) return 0;
        return _.source[idx];
    }

    fn skipWsAndComments(*_) {
        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                _.pos += 1;
                continue;
            }
            if (c == '/' && _.peekAt(1) == '/') {
                _.pos += 2;
                while (_.pos < _.source.len && _.source[_.pos] != '\n') {
                    _.pos += 1;
                }
                continue;
            }
            if (c == '/' && _.peekAt(1) == '*') {
                _.pos += 2;
                while (_.pos + 1 < _.source.len) {
                    if (_.source[_.pos] == '*' && _.source[_.pos + 1] == '/') {
                        _.pos += 2;
                        break;
                    }
                    _.pos += 1;
                }
                continue;
            }
            break;
        }
    }

    fn matchByte(*_, ch: u8): bool {
        _.skipWsAndComments();
        if (_.pos < _.source.len && _.source[_.pos] == ch) {
            _.pos += 1;
            return true;
        }
        return false;
    }

    fn matchStr(*_, s: []const u8): bool {
        _.skipWsAndComments();
        if (_.pos + s.len > _.source.len) return false;
        if (!std.mem.eql(u8, _.source[_.pos .. _.pos + s.len], s)) return false;
        _.pos += s.len;
        return true;
    }

    fn readIdent(*_): []const u8 {
        _.skipWsAndComments();
        const start = _.pos;
        if (_.pos >= _.source.len) return "";
        const first = _.source[_.pos];
        if (!isIdentStart(first)) return "";
        _.pos += 1;
        while (_.pos < _.source.len && isIdentContinue(_.source[_.pos])) {
            _.pos += 1;
        }
        return _.source[start.._.pos];
    }

    fn peekKeyword(kw: []const u8): bool {
        if (_.pos + kw.len > _.source.len) return false;
        if (!std.mem.eql(u8, _.source[_.pos .. _.pos + kw.len], kw)) return false;
        if (_.pos + kw.len < _.source.len && isIdentContinue(_.source[_.pos + kw.len])) return false;
        return true;
    }

    fn parseStringLiteral(*_, quote: u8): u32! {
        let buf = std.array_list.Managed(u8).init(_.allocator);
        defer buf.deinit();
        _.pos += 1;
        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            _.pos += 1;
            if (c == quote) break;
            if (c == '\\' && _.pos < _.source.len) {
                const esc = _.source[_.pos];
                _.pos += 1;
                if (esc == 'n') {
                    buf.append('\n')?;
                } else if (esc == 'r') {
                    buf.append('\r')?;
                } else if (esc == 't') {
                    buf.append('\t')?;
                } else if (esc == '0') {
                    buf.append(0)?;
                } else if (esc == '\\') {
                    buf.append('\\')?;
                } else if (esc == '"') {
                    buf.append('"')?;
                } else if (esc == '\'') {
                    buf.append('\'')?;
                } else if (esc == '`') {
                    buf.append('`')?;
                } else {
                    buf.append(esc)?;
                }
            } else {
                buf.append(c)?;
            }
        }
        return _.emitString(buf.items);
    }

    fn parseNumberLiteral(*_): u32! {
        const start = _.pos;
        let is_float = false;
        let buf = std.array_list.Managed(u8).init(_.allocator);
        defer buf.deinit();

        if (_.source[_.pos] == '0' && _.pos + 1 < _.source.len && (_.source[_.pos + 1] == 'x' || _.source[_.pos + 1] == 'X')) {
            buf.append('0')?;
            buf.append('x')?;
            _.pos += 2;
            while (_.pos < _.source.len) {
                const c = _.source[_.pos];
                if (c == '_') {
                    _.pos += 1;
                    continue;
                }
                if (isHexDigit(c)) {
                    buf.append(c)?;
                    _.pos += 1;
                } else {
                    break;
                }
            }
            const parsed = std.fmt.parseInt(i64, buf.items, 0) catch 0;
            return _.emitInteger(parsed);
        }

        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            if (c == '_') {
                _.pos += 1;
                continue;
            }
            if (c >= '0' && c <= '9') {
                buf.append(c)?;
                _.pos += 1;
            } else if (c == '.' && !is_float) {
                is_float = true;
                buf.append(c)?;
                _.pos += 1;
            } else if ((c == 'e' || c == 'E') && !is_float) {
                is_float = true;
                buf.append(c)?;
                _.pos += 1;
                if (_.pos < _.source.len && (_.source[_.pos] == '+' || _.source[_.pos] == '-')) {
                    buf.append(_.source[_.pos])?;
                    _.pos += 1;
                }
            } else {
                break;
            }
        }
        * = start;
        if (is_float) {
            const fval = std.fmt.parseFloat(f64, buf.items) catch 0.0;
            return _.emitDouble(fval);
        }
        const ival = std.fmt.parseInt(i64, buf.items, 10) catch {
            const fval = std.fmt.parseFloat(f64, buf.items) catch 0.0;
            return _.emitDouble(fval);
        };
        if (ival >= -2147483648 && ival <= 2147483647) {
            return _.emitInteger(ival);
        }
        return _.emitDouble(@as(f64, @floatFromInt(ival)));
    }

    fn parsePrimary(*_): u32!anyerror {
        _.skipWsAndComments();
        if (_.atEnd()) return _.emitUndefined();
        const c = _.peek();
        if (c == '"' || c == '\'' || c == '`') {
            return _.parseStringLiteral(c);
        }
        if (c >= '0' && c <= '9') {
            return _.parseNumberLiteral();
        }
        if (c == '(') {
            _.pos += 1;
            const inner = _.parseExpr()?;
            * = _.matchByte(')');
            return inner;
        }
        if (isIdentStart(c)) {
            const name = _.readIdent();
            if (std.mem.eql(u8, name, "undefined")) return _.emitUndefined();
            if (std.mem.eql(u8, name, "null")) return _.emitNull();
            if (std.mem.eql(u8, name, "true")) return _.emitBoolean(true);
            if (std.mem.eql(u8, name, "false")) return _.emitBoolean(false);
            if (std.mem.eql(u8, name, "globalThis")) return _.emitGlobalThis();
            if (val := _.findLocal(name)) {
                return val;
            }
            const g = _.emitGlobalThis()?;
            const pk = _.internPropKey(name)?;
            return _.emitPropGet(g, pk);
        }
        _.pos += 1;
        return _.emitUndefined();
    }

    fn parseCallArgs(*_): std.array_list.Managed(u32)!anyerror {
        let args = std.array_list.Managed(u32).init(_.allocator);
        errdefer args.deinit();
        _.skipWsAndComments();
        if (_.matchByte(')')) {
            return move args;
        }
        while (!_.atEnd()) {
            const arg = _.parseExpr()?;
            args.append(arg)?;
            _.skipWsAndComments();
            if (_.matchByte(',')) {
                _.skipWsAndComments();
                if (_.matchByte(')')) break;
                continue;
            }
            * = _.matchByte(')');
            break;
        }
        return move args;
    }

    fn parsePostfix(*_): u32!anyerror {
        let obj = _.parsePrimary()?;
        let last_this = wire_records.NONE;
        let last_key = wire_records.NONE;
        while (true) {
            _.skipWsAndComments();
            if (_.peek() == '.' && _.peekAt(1) != '.') {
                _.pos += 1;
                const prop = _.readIdent();
                if (prop.len == 0) break;
                const pk = _.internPropKey(prop)?;
                last_this = obj;
                last_key = pk;
                obj = _.emitPropGet(obj, pk)?;
                continue;
            }
            if (_.peek() == '(') {
                _.pos += 1;
                let args = _.parseCallArgs()?;
                defer args.deinit();
                obj = _.emitCall(obj, last_this, args.items, last_key)?;
                last_this = wire_records.NONE;
                last_key = wire_records.NONE;
                continue;
            }
            break;
        }
        return obj;
    }

    fn parseUnary(*_): u32!anyerror {
        _.skipWsAndComments();
        if (_.peek() == '-' && _.peekAt(1) != '-') {
            _.pos += 1;
            const operand = _.parseUnary()?;
            return _.emitUnary(wire_records.OPCODE_NEGATE, 0, operand);
        }
        if (_.peek() == '+' && _.peekAt(1) != '+') {
            _.pos += 1;
            return _.parseUnary();
        }
        if (_.peek() == '!' && _.peekAt(1) != '=') {
            _.pos += 1;
            const operand = _.parseUnary()?;
            return _.emitUnary(wire_records.OPCODE_LOGICAL_NOT, wire_records.NONE, operand);
        }
        return _.parsePostfix();
    }

    fn parseMul(*_): u32!anyerror {
        let lhs = _.parseUnary()?;
        while (true) {
            _.skipWsAndComments();
            const c = _.peek();
            if (c == '*' && _.peekAt(1) != '=') {
                _.pos += 1;
                const rhs = _.parseUnary()?;
                lhs = _.emitBinary(wire_records.OPCODE_MUL, 0, lhs, rhs)?;
            } else if (c == '/' && _.peekAt(1) != '/' && _.peekAt(1) != '*' && _.peekAt(1) != '=') {
                _.pos += 1;
                const rhs = _.parseUnary()?;
                lhs = _.emitBinary(wire_records.OPCODE_DIV, 0, lhs, rhs)?;
            } else if (c == '%' && _.peekAt(1) != '=') {
                _.pos += 1;
                const rhs = _.parseUnary()?;
                lhs = _.emitBinary(wire_records.OPCODE_MOD, 0, lhs, rhs)?;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseAdd(*_): u32!anyerror {
        let lhs = _.parseMul()?;
        while (true) {
            _.skipWsAndComments();
            const c = _.peek();
            if (c == '+' && _.peekAt(1) != '+' && _.peekAt(1) != '=') {
                _.pos += 1;
                const rhs = _.parseMul()?;
                lhs = _.emitBinary(wire_records.OPCODE_ADD, 0, lhs, rhs)?;
            } else if (c == '-' && _.peekAt(1) != '-' && _.peekAt(1) != '=') {
                _.pos += 1;
                const rhs = _.parseMul()?;
                lhs = _.emitBinary(wire_records.OPCODE_SUB, 0, lhs, rhs)?;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseRel(*_): u32!anyerror {
        let lhs = _.parseAdd()?;
        while (true) {
            _.skipWsAndComments();
            if (_.matchStr("<=")) {
                const rhs = _.parseAdd()?;
                lhs = _.emitBinary(wire_records.OPCODE_LESS_EQ, 0, lhs, rhs)?;
            } else if (_.matchStr(">=")) {
                const rhs = _.parseAdd()?;
                lhs = _.emitBinary(wire_records.OPCODE_GREATER_EQ, 0, lhs, rhs)?;
            } else if (_.peek() == '<' && _.peekAt(1) != '<') {
                _.pos += 1;
                const rhs = _.parseAdd()?;
                lhs = _.emitBinary(wire_records.OPCODE_LESS, 0, lhs, rhs)?;
            } else if (_.peek() == '>' && _.peekAt(1) != '>') {
                _.pos += 1;
                const rhs = _.parseAdd()?;
                lhs = _.emitBinary(wire_records.OPCODE_GREATER, 0, lhs, rhs)?;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseEq(*_): u32!anyerror {
        let lhs = _.parseRel()?;
        while (true) {
            _.skipWsAndComments();
            if (_.matchStr("===")) {
                const rhs = _.parseRel()?;
                lhs = _.emitBinary(wire_records.OPCODE_STRICT_EQ, wire_records.NONE, lhs, rhs)?;
            } else if (_.matchStr("!==")) {
                const rhs = _.parseRel()?;
                const eq = _.emitBinary(wire_records.OPCODE_STRICT_EQ, wire_records.NONE, lhs, rhs)?;
                lhs = _.emitUnary(wire_records.OPCODE_LOGICAL_NOT, wire_records.NONE, eq)?;
            } else if (_.matchStr("==")) {
                const rhs = _.parseRel()?;
                lhs = _.emitBinary(wire_records.OPCODE_EQ, 0, lhs, rhs)?;
            } else if (_.matchStr("!=")) {
                const rhs = _.parseRel()?;
                const eq = _.emitBinary(wire_records.OPCODE_EQ, 0, lhs, rhs)?;
                lhs = _.emitUnary(wire_records.OPCODE_LOGICAL_NOT, wire_records.NONE, eq)?;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseExpr(*_): u32!anyerror {
        return _.parseEq();
    }

    fn skipTypeAnnotation(*_) {
        _.skipWsAndComments();
        if (!_.matchByte(':')) return;
        let depth: usize = 0;
        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            if (c == '<' || c == '(' || c == '[' || c == '{') {
                depth += 1;
            } else if (c == '>' || c == ')' || c == ']' || c == '}') {
                if (depth > 0) depth -= 1;
            } else if (depth == 0 && (c == '=' || c == ';' || c == '\n')) {
                break;
            }
            _.pos += 1;
        }
    }

    fn parseStatement(*_)! {
        _.skipWsAndComments();
        if (_.atEnd()) return;
        if (_.matchByte(';')) return;

        if (_.peekKeyword("const") || _.peekKeyword("let") || _.peekKeyword("var")) {
            const kw = _.readIdent();
            * = kw;
            const name = _.readIdent();
            _.skipTypeAnnotation();
            let val = wire_records.NONE;
            if (_.matchByte('=')) {
                val = _.parseExpr()?;
            } else {
                val = _.emitUndefined()?;
            }
            if (name.len > 0) {
                _.setLocal(name, val)?;
            }
            * = _.matchByte(';');
            return;
        }

        if (_.peekKeyword("return")) {
            const kw = _.readIdent();
            * = kw;
            _.skipWsAndComments();
            if (_.atEnd() || _.peek() == ';') {
                * = _.matchByte(';');
                _.return_val = _.emitUndefined()?;
                _.has_return = true;
                return;
            }
            const val = _.parseExpr()?;
            * = _.matchByte(';');
            _.return_val = val;
            _.has_return = true;
            return;
        }

        // Ignore empty export/import lines lightly in Phase 2G Batch 1
        if (_.peekKeyword("export")) {
            const kw = _.readIdent();
            * = kw;
            return;
        }

        const expr_val = _.parseExpr()?;
        * = expr_val;
        * = _.matchByte(';');
    }

    fn lowerAll(*_, entry_path: []const u8)! {
        // String[0] is always the module path.
        * = _.internString(entry_path)?;

        // Emit block header placeholder (6 words).
        let h: usize = 0;
        while (h < 6) : (h += 1) {
            _.emitWord(0)?;
        }

        while (!_.atEnd()) {
            const before = _.pos;
            _.parseStatement()?;
            if (_.has_return) break;
            if (_.pos == before) {
                _.pos += 1;
            }
        }

        let ret_val = _.return_val;
        if (!_.has_return) {
            ret_val = _.emitUndefined()?;
        }

        // Patch block header: 0 params, inst_count, ordinary, no handler, loop_depth=0, normal freq.
        _.code.items[0] = 0;
        _.code.items[1] = _.inst_count;
        _.code.items[2] = wire_records.BLOCK_ROLE_ORDINARY;
        _.code.items[3] = wire_records.NONE;
        _.code.items[4] = 0;
        _.code.items[5] = wire_records.BLOCK_FREQUENCY_NORMAL;

        // Terminator: Return(ret_val) (4 words).
        _.emitWord(wire_records.TERMINATOR_RETURN)?;
        _.emitWord(wire_records.NONE)?;
        _.emitWord(0)?;
        _.emitWord(ret_val)?;
    }
};

fn isIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$';
}

fn isIdentContinue(c: u8): bool {
    return isIdentStart(c) || (c >= '0' && c <= '9');
}

fn isHexDigit(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

/// Maps common JavaScript / Bun builtin names to their exact index in
/// `AOTBuiltinTableNames.cpp` (`builtinTableTextNames`). Returning the
/// matching slot prevents `JSC::AOT::Typed::StringTable::appendBuiltinNames()`
/// from asserting on `!find(..., text)`.
pub fn lookupBuiltinName(name: []const u8): u32 {
    if (name.len == 0) return wire_records.NONE;
    const c = name[0];
    if (c == 'A') {
        if (std.mem.eql(u8, name, "Array")) return 188;
    } else if (c == 'B') {
        if (std.mem.eql(u8, name, "Boolean")) return 216;
        if (std.mem.eql(u8, name, "Bun")) return 225;
    } else if (c == 'D') {
        if (std.mem.eql(u8, name, "Date")) return 310;
    } else if (c == 'E') {
        if (std.mem.eql(u8, name, "E")) return 335;
        if (std.mem.eql(u8, name, "Error")) return 756;
    } else if (c == 'J') {
        if (std.mem.eql(u8, name, "JSON")) return 908;
    } else if (c == 'M') {
        if (std.mem.eql(u8, name, "Math")) return 942;
    } else if (c == 'N') {
        if (std.mem.eql(u8, name, "Number")) return 1026;
    } else if (c == 'O') {
        if (std.mem.eql(u8, name, "Object")) return 1047;
    } else if (c == 'P') {
        if (std.mem.eql(u8, name, "PI")) return 1052;
        if (std.mem.eql(u8, name, "Promise")) return 1110;
    } else if (c == 'R') {
        if (std.mem.eql(u8, name, "RangeError")) return 1135;
    } else if (c == 'S') {
        if (std.mem.eql(u8, name, "String")) return 1320;
        if (std.mem.eql(u8, name, "SyntaxError")) return 1330;
    } else if (c == 'T') {
        if (std.mem.eql(u8, name, "TypeError")) return 1368;
    } else if (c == 'a') {
        if (std.mem.eql(u8, name, "abs")) return 1572;
        if (std.mem.eql(u8, name, "arch")) return 1675;
        if (std.mem.eql(u8, name, "argv")) return 1682;
        if (std.mem.eql(u8, name, "assert")) return 1711;
        if (std.mem.eql(u8, name, "assign")) return 1718;
    } else if (c == 'c') {
        if (std.mem.eql(u8, name, "ceil")) return 1876;
        if (std.mem.eql(u8, name, "console")) return 1982;
        if (std.mem.eql(u8, name, "cwd")) return 2116;
    } else if (c == 'd') {
        if (std.mem.eql(u8, name, "debug")) return 2139;
        if (std.mem.eql(u8, name, "dir")) return 2211;
    } else if (c == 'e') {
        if (std.mem.eql(u8, name, "entries")) return 2306;
        if (std.mem.eql(u8, name, "env")) return 2313;
        if (std.mem.eql(u8, name, "error")) return 2322;
        if (std.mem.eql(u8, name, "exit")) return 2369;
    } else if (c == 'f') {
        if (std.mem.eql(u8, name, "floor")) return 2467;
        if (std.mem.eql(u8, name, "freeze")) return 2508;
    } else if (c == 'g') {
        if (std.mem.eql(u8, name, "globalThis")) return 2736;
    } else if (c == 'i') {
        if (std.mem.eql(u8, name, "includes")) return 2880;
        if (std.mem.eql(u8, name, "indexOf")) return 2886;
        if (std.mem.eql(u8, name, "info")) return 2893;
        if (std.mem.eql(u8, name, "isFinite")) return 3073;
        if (std.mem.eql(u8, name, "isNaN")) return 3104;
    } else if (c == 'j') {
        if (std.mem.eql(u8, name, "join")) return 3194;
    } else if (c == 'k') {
        if (std.mem.eql(u8, name, "keys")) return 3298;
    } else if (c == 'l') {
        if (std.mem.eql(u8, name, "length")) return 3336;
        if (std.mem.eql(u8, name, "log")) return 3380;
    } else if (c == 'm') {
        if (std.mem.eql(u8, name, "max")) return 3430;
        if (std.mem.eql(u8, name, "message")) return 3453;
        if (std.mem.eql(u8, name, "min")) return 3466;
    } else if (c == 'n') {
        if (std.mem.eql(u8, name, "name")) return 3520;
    } else if (c == 'p') {
        if (std.mem.eql(u8, name, "parse")) return 3869;
        if (std.mem.eql(u8, name, "parseFloat")) return 3874;
        if (std.mem.eql(u8, name, "parseInt")) return 3875;
        if (std.mem.eql(u8, name, "platform")) return 3937;
        if (std.mem.eql(u8, name, "pop")) return 3945;
        if (std.mem.eql(u8, name, "pow")) return 3956;
        if (std.mem.eql(u8, name, "process")) return 3976;
        if (std.mem.eql(u8, name, "push")) return 4016;
    } else if (c == 'r') {
        if (std.mem.eql(u8, name, "round")) return 4291;
    } else if (c == 's') {
        if (std.mem.eql(u8, name, "slice")) return 4553;
        if (std.mem.eql(u8, name, "split")) return 4582;
        if (std.mem.eql(u8, name, "sqrt")) return 4590;
        if (std.mem.eql(u8, name, "stderr")) return 4618;
        if (std.mem.eql(u8, name, "stdout")) return 4621;
        if (std.mem.eql(u8, name, "stringify")) return 4660;
    } else if (c == 't') {
        if (std.mem.eql(u8, name, "toLowerCase")) return 4870;
        if (std.mem.eql(u8, name, "toString")) return 4901;
        if (std.mem.eql(u8, name, "toUpperCase")) return 4912;
        if (std.mem.eql(u8, name, "trace")) return 4925;
        if (std.mem.eql(u8, name, "trim")) return 4940;
    } else if (c == 'v') {
        if (std.mem.eql(u8, name, "valueOf")) return 5058;
        if (std.mem.eql(u8, name, "values")) return 5059;
        if (std.mem.eql(u8, name, "version")) return 5063;
    } else if (c == 'w') {
        if (std.mem.eql(u8, name, "warn")) return 5078;
        if (std.mem.eql(u8, name, "write")) return 5121;
    }
    return wire_records.NONE;
}

let empty_source_buf: [0]u8 = undefined;

pub fn readEntrySource(allocator: std.mem.Allocator, entry_path: []const u8): []u8 {
    if (entry_path.len == 0) {
        return empty_source_buf[0..0];
    }
    return std.fs.cwd().readFileAlloc(allocator, entry_path, 16 * 1024 * 1024) catch {
        return empty_source_buf[0..0];
    };
}

pub fn lowerSource(allocator: std.mem.Allocator, entry_path: []const u8, source: []const u8): LoweredModule! {
    let mod = LoweredModule.init(allocator, source);
    errdefer mod.~init();
    mod.lowerAll(entry_path)?;
    return move mod;
}
