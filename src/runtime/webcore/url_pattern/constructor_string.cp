// Source: bun-v1.5.0 src/runtime/webcore/url_pattern/constructor_string.rs | Eco: bun-only

//! <https://urlpattern.spec.whatwg.org/#constructor-string-parsing>

pub type JsHeap = *!?;
pub type TokensHandle = *!?;
pub type RegExpHandle = *!?;

pub err ConstructorStringError {
    PatternError,
    PendingException,
}

pub enum Kind: u8 {
    Protocol = 0,
    Username = 1,
    Password = 2,
    Hostname = 3,
    Port = 4,
    Pathname = 5,
    Search = 6,
    Hash = 7,
}

pub enum TokenType: u8 {
    Open = 0,
    Close = 1,
    Regexp = 2,
    Name = 3,
    Char = 4,
    EscapedChar = 5,
    OtherModifier = 6,
    Asterisk = 7,
    End = 8,
    InvalidChar = 9,
}

pub enum Policy: u8 {
    Strict = 0,
    Lenient = 1,
}

pub enum Encoding: u8 {
    Default = 0,
    Protocol = 1,
}

/// In the order of a URL.
pub enum StateKind: u8 {
    Init = 0,
    Protocol = 1,
    Authority = 2,
    Username = 3,
    Password = 4,
    Hostname = 5,
    Port = 6,
    Pathname = 7,
    Search = 8,
    Hash = 9,
    Done = 10,
}

pub struct State {
    kind: StateKind = StateKind.Init,
    /// IPv6 bracket depth when `kind == StateKind.Hostname`.
    depth: usize = 0,

    static fn of(kind: StateKind): State {
        return State{ kind: kind, depth: 0 };
    }

    static fn hostname(depth: usize): State {
        return State{ kind: StateKind.Hostname, depth: depth };
    }

    fn lessThan(other: State): bool {
        if (u8(_.kind) != u8(other.kind)) {
            return u8(_.kind) < u8(other.kind);
        }
        return _.depth < other.depth;
    }
}

@c pub struct EncodedSlice {
    ptr: ([*]const u8!)?,
    len: usize,
    is_utf16: bool,

    static fn empty(): EncodedSlice {
        return EncodedSlice{
            ptr: null,
            len: 0,
            is_utf16: false,
        };
    }

    static fn latin1(bytes: string): EncodedSlice {
        return EncodedSlice{
            ptr: bytes.ptr,
            len: bytes.len,
            is_utf16: false,
        };
    }

    fn charAt(pos: usize): u16 {
        if (p := _.ptr) {
            if (_.is_utf16) {
                const lo = u16(unsafe { p[pos * 2] });
                const hi = u16(unsafe { p[pos * 2 + 1] });
                return lo | (hi << 8);
            }
            return u16(unsafe { p[pos] });
        }
        return 0;
    }

    fn substringWithRange(start: usize, end: usize): EncodedSlice {
        if (p := _.ptr) {
            const byte_offset = if (_.is_utf16) start * 2 else start;
            const sub_len = if (end > start) end - start else 0;
            return EncodedSlice{
                ptr: unsafe { p + byte_offset },
                len: sub_len,
                is_utf16: _.is_utf16,
            };
        }
        return EncodedSlice.empty();
    }
}

@c pub struct TokenInfo {
    kind: u8,
    index: u32,
    value_start: u32,
    value_end: u32,
}

pub struct Components {
    present: [8]bool = [false; 8],
    values: [8]EncodedSlice = [EncodedSlice.empty(); 8],

    static fn defaultComponents(): Components {
        return Components{
            present: [false; 8],
            values: [EncodedSlice.empty(); 8],
        };
    }

    fn set(*_, kind: Kind, val: EncodedSlice) {
        const idx = usize(u8(kind));
        _.present[idx] = true;
        _.values[idx] = val;
    }

    fn isSome(kind: Kind): bool {
        return _.present[usize(u8(kind))];
    }

    fn getOrInsert(*_, kind: Kind, val: EncodedSlice) {
        const idx = usize(u8(kind));
        if (!_.present[idx]) {
            _.present[idx] = true;
            _.values[idx] = val;
        }
    }
}

pub struct TokensGuard {
    handle: TokensHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__URLPattern__Tokens__drop(_.handle); }
            _.handle = null;
        }
    }
}

pub struct RegExpGuard {
    handle: RegExpHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__URLPattern__RegExp__drop(_.handle); }
            _.handle = null;
        }
    }
}

pub @c {
    fn Bun__URLPattern__Tokens__new(): TokensHandle;
    fn Bun__URLPattern__Tokens__drop(tokens: TokensHandle);
    fn Bun__URLPattern__Tokens__len(tokens: TokensHandle): usize;
    fn Bun__URLPattern__Tokens__get(tokens: TokensHandle, index: usize, out: *TokenInfo!): bool;
    fn Bun__URLPattern__tokenize(
        heap: JsHeap,
        input: *const EncodedSlice!,
        policy: u8,
        tokens: TokensHandle,
    ): bool;
    fn Bun__URLPattern__compileProtocol(
        heap: JsHeap,
        input: *const EncodedSlice!,
        out_regexp: *RegExpHandle!,
    ): bool;
    fn Bun__URLPattern__matchesSpecialScheme(
        heap: JsHeap,
        reg_exp: RegExpHandle,
        out_matched: *bool!,
    ): bool;
    fn Bun__URLPattern__RegExp__drop(reg_exp: RegExpHandle);
    fn Bun__JsHeap__checkTermination(heap: JsHeap): bool;
}

struct Parser {
    input: EncodedSlice,
    tokens: TokensGuard,
    result: Components,
    component_start: usize = 0,
    token_index: usize = 0,
    token_increment: usize = 1,
    protocol_matches_special_scheme: bool = false,
    state: State = State.of(StateKind.Init),

    fn rewind(*_) {
        _.token_index = _.component_start;
        _.token_increment = 0;
    }

    fn rewindAndSetState(*_, state: State) {
        _.rewind();
        _.state = state;
    }

    fn tokenAt(index: usize): TokenInfo? {
        let info = TokenInfo{ kind: u8(TokenType.End), index: 0, value_start: 0, value_end: 0 };
        if (unsafe { Bun__URLPattern__Tokens__get(_.tokens.handle, index, &info) }) {
            return info;
        }
        return null;
    }

    fn hasValue(token_index: usize, character: u8): bool {
        if (tok := _.tokenAt(token_index)) {
            const val_len = usize(tok.value_end - tok.value_start);
            return val_len == 1 && _.input.charAt(usize(tok.value_start)) == u16(character);
        }
        return false;
    }

    /// <https://urlpattern.spec.whatwg.org/#is-a-non-special-pattern-char>
    fn isCharAt(token_index: usize, character: u8): bool {
        if (tok := _.tokenAt(token_index)) {
            const is_non_special = tok.kind == u8(TokenType.Char)
                || tok.kind == u8(TokenType.EscapedChar)
                || tok.kind == u8(TokenType.InvalidChar);
            return is_non_special && _.hasValue(token_index, character);
        }
        return false;
    }

    fn isChar(character: u8): bool {
        return _.isCharAt(_.token_index, character);
    }

    fn isSearchPrefix(): bool {
        if (_.isChar('?')) {
            return true;
        }
        if (!_.hasValue(_.token_index, '?')) {
            return false;
        }
        if (_.token_index == 0) {
            return true;
        }
        if (prev := _.tokenAt(_.token_index - 1)) {
            return prev.kind != u8(TokenType.Name)
                && prev.kind != u8(TokenType.Regexp)
                && prev.kind != u8(TokenType.Close)
                && prev.kind != u8(TokenType.Asterisk);
        }
        return true;
    }

    fn componentString(): EncodedSlice {
        const start_tok = _.tokenAt(_.component_start) ?? TokenInfo{ kind: 0, index: 0, value_start: 0, value_end: 0 };
        const cur_tok = _.tokenAt(_.token_index) ?? TokenInfo{ kind: 0, index: 0, value_start: 0, value_end: 0 };
        return _.input.substringWithRange(usize(start_tok.index), usize(cur_tok.index));
    }

    fn changeState(*_, new_state: State, skip: usize) {
        const text = _.componentString();
        switch (_.state.kind) {
            .Init, .Authority, .Done => {}
            .Protocol => _.result.set(Kind.Protocol, text),
            .Username => _.result.set(Kind.Username, text),
            .Password => _.result.set(Kind.Password, text),
            .Hostname => _.result.set(Kind.Hostname, text),
            .Port => _.result.set(Kind.Port, text),
            .Pathname => _.result.set(Kind.Pathname, text),
            .Search => _.result.set(Kind.Search, text),
            .Hash => _.result.set(Kind.Hash, text),
        }

        if (_.state.kind != StateKind.Init && new_state.kind != StateKind.Done) {
            const host_state = State.hostname(0);
            if (_.state.lessThan(host_state) && host_state.lessThan(new_state)) {
                _.result.getOrInsert(Kind.Hostname, EncodedSlice.empty());
            }
            const path_state = State.of(StateKind.Pathname);
            if (_.state.lessThan(path_state) && path_state.lessThan(new_state)) {
                const pathname = if (_.protocol_matches_special_scheme)
                    EncodedSlice.latin1("/")
                else
                    EncodedSlice.latin1("");
                _.result.getOrInsert(Kind.Pathname, pathname);
            }
            const search_state = State.of(StateKind.Search);
            if (_.state.lessThan(search_state) && search_state.lessThan(new_state)) {
                _.result.getOrInsert(Kind.Search, EncodedSlice.empty());
            }
        }

        _.state = new_state;
        _.token_index += skip;
        _.component_start = _.token_index;
        _.token_increment = 0;
    }

    fn endProtocol(*_, heap: JsHeap): void!ConstructorStringError {
        // Unlike the spec, a `:` after what is no protocol pattern is passed over.
        const proto_slice = _.componentString();
        let reg_exp_raw: RegExpHandle = null;
        if (!unsafe { Bun__URLPattern__compileProtocol(heap, &proto_slice, &reg_exp_raw) }) {
            if (!unsafe { Bun__JsHeap__checkTermination(heap) }) {
                return error.PendingException;
            }
            return;
        }
        let reg_exp = RegExpGuard{ handle: reg_exp_raw };
        let is_special: bool = false;
        if (!unsafe { Bun__URLPattern__matchesSpecialScheme(heap, reg_exp.handle, &is_special) }) {
            return error.PendingException;
        }
        _.protocol_matches_special_scheme = is_special;
        if (_.isCharAt(_.token_index + 1, '/') && _.isCharAt(_.token_index + 2, '/')) {
            _.changeState(State.of(StateKind.Authority), 3);
        } else if (_.protocol_matches_special_scheme) {
            _.changeState(State.of(StateKind.Authority), 1);
        } else {
            _.changeState(State.of(StateKind.Pathname), 1);
        }
    }

    fn updateState(*_, heap: JsHeap): void!ConstructorStringError {
        switch (_.state.kind) {
            .Init => {
                if (_.isChar(':')) {
                    _.rewindAndSetState(State.of(StateKind.Protocol));
                }
            }
            .Protocol => {
                if (_.isChar(':')) {
                    _.endProtocol(heap)?;
                }
            }
            .Authority => {
                if (_.isChar('@')) {
                    _.rewindAndSetState(State.of(StateKind.Username));
                } else if (_.isChar('/') || _.isSearchPrefix() || _.isChar('#')) {
                    _.rewindAndSetState(State.hostname(0));
                }
            }
            .Username => {
                if (_.isChar(':')) {
                    _.changeState(State.of(StateKind.Password), 1);
                } else if (_.isChar('@')) {
                    _.changeState(State.hostname(0), 1);
                }
            }
            .Password => {
                if (_.isChar('@')) {
                    _.changeState(State.hostname(0), 1);
                }
            }
            .Hostname => {
                if (_.isChar('[')) {
                    _.state = State.hostname(_.state.depth + 1);
                } else if (_.state.depth >= 1 && _.isChar(']')) {
                    // Unlike the spec, a `]` that closes nothing is passed over.
                    _.state = State.hostname(_.state.depth - 1);
                } else if (_.state.depth == 0 && _.isChar(':')) {
                    _.changeState(State.of(StateKind.Port), 1);
                } else if (_.isChar('/')) {
                    _.changeState(State.of(StateKind.Pathname), 0);
                } else if (_.isSearchPrefix()) {
                    _.changeState(State.of(StateKind.Search), 1);
                } else if (_.isChar('#')) {
                    _.changeState(State.of(StateKind.Hash), 1);
                }
            }
            .Port => {
                if (_.isChar('/')) {
                    _.changeState(State.of(StateKind.Pathname), 0);
                } else if (_.isSearchPrefix()) {
                    _.changeState(State.of(StateKind.Search), 1);
                } else if (_.isChar('#')) {
                    _.changeState(State.of(StateKind.Hash), 1);
                }
            }
            .Pathname => {
                if (_.isSearchPrefix()) {
                    _.changeState(State.of(StateKind.Search), 1);
                } else if (_.isChar('#')) {
                    _.changeState(State.of(StateKind.Hash), 1);
                }
            }
            .Search => {
                if (_.isChar('#')) {
                    _.changeState(State.of(StateKind.Hash), 1);
                }
            }
            .Hash, .Done => {}
        }
    }
}

pub fn parse(heap: JsHeap, input: EncodedSlice): Components!ConstructorStringError {
    let parser = Parser{
        input: input,
        tokens: TokensGuard{ handle: unsafe { Bun__URLPattern__Tokens__new() } },
        result: Components.defaultComponents(),
        component_start: 0,
        token_index: 0,
        token_increment: 1,
        protocol_matches_special_scheme: false,
        state: State.of(StateKind.Init),
    };
    if (!unsafe { Bun__URLPattern__tokenize(heap, &input, u8(Policy.Lenient), parser.tokens.handle) }) {
        return error.PatternError;
    }

    let group_depth: usize = 0;
    while (parser.state.kind != StateKind.Done) {
        parser.token_increment = 1;
        const tok = parser.tokenAt(parser.token_index) ?? TokenInfo{
            kind: u8(TokenType.End),
            index: 0,
            value_start: 0,
            value_end: 0,
        };
        if (tok.kind == u8(TokenType.End)) {
            if (parser.state.kind == StateKind.Init) {
                parser.rewind();
                if (parser.isChar('#')) {
                    parser.changeState(State.of(StateKind.Hash), 1);
                } else if (parser.isSearchPrefix()) {
                    parser.changeState(State.of(StateKind.Search), 1);
                } else {
                    parser.changeState(State.of(StateKind.Pathname), 0);
                }
            } else if (parser.state.kind == StateKind.Authority) {
                parser.rewindAndSetState(State.hostname(0));
            } else {
                parser.changeState(State.of(StateKind.Done), 0);
            }
        } else if (tok.kind == u8(TokenType.Open)) {
            group_depth += 1;
        } else if (tok.kind == u8(TokenType.Close) && group_depth > 0) {
            group_depth -= 1;
            parser.updateState(heap)?;
        } else if (group_depth > 0) {
            // Skip tokens inside an open group.
        } else {
            parser.updateState(heap)?;
        }
        parser.token_index += parser.token_increment;
    }

    if (parser.result.isSome(Kind.Hostname)) {
        parser.result.getOrInsert(Kind.Port, EncodedSlice.empty());
    }
    return parser.result;
}
