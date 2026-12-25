// Source: bun-v1.5.0 src/format/js/settled/tree.rs | Eco: standalone
//! The syntax tree of one top-level statement, plus shared RAII containers for `settled/`.

/// RAII growable list isolating `std.heap.c_allocator` inside `unsafe {}`.
pub struct OwnedList<T> {
    ptr: [*]T! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedList<T> { return OwnedList<T>{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const T {
        if (_.len_val == 0) { let empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn sliceMut(*_): []T {
        if (_.len_val == 0) { let empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn get(index: usize): T? { return if (index >= _.len_val) null else unsafe { _.ptr[index] }; }
    fn clear(*_) { _.len_val = 0; }
    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(T, new_cap) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, item: T) { _.reserve(1); unsafe { _.ptr[_.len_val] = item; } _.len_val += 1; }
    fn truncate(*_, new_len: usize) { if (new_len < _.len_val) _.len_val = new_len; }
    ~init() {
        if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); } _.len_val = 0; _.cap_val = 0; }
    }
}

/// RAII owned byte buffer isolating `std.heap.c_allocator` inside `unsafe {}`.
pub struct ByteBuf {
    ptr: [*]u8! = undefined, len_val: usize = 0, cap_val: usize = 0,
    static fn init(): ByteBuf { return ByteBuf{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    static fn fromSlice(data: []const u8): ByteBuf { let buf = ByteBuf.init(); buf.appendSlice(data); return move buf; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const u8 { return if (_.len_val == 0) "" else unsafe { _.ptr[0.._.len_val] }; }
    fn clear(*_) { _.len_val = 0; }
    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 64 else _.cap_val * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, byte: u8) { _.reserve(1); unsafe { _.ptr[_.len_val] = byte; } _.len_val += 1; }
    fn appendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        _.reserve(data.len);
        unsafe { @memcpy(_.ptr[_.len_val.._.len_val + data.len], data); }
        _.len_val += data.len;
    }
    ~init() {
        if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); } _.len_val = 0; _.cap_val = 0; }
    }
}

/// Which operand of a binary expression.
pub enum Side: u8 { Left, Right }

pub type Id = u32;
pub const NONE: Id = 0;

/// Token kinds shared across `lexer`, `tree`, `parser`, and `emit` (mirrors `lexer::T`).
pub enum TokenKind: u8 {
    Unknown, Eof,
    OpenBrace, CloseBrace, OpenParen, CloseParen, OpenBracket, CloseBracket,
    Dot, DotDotDot, Semicolon, Comma, Question, QuestionDot, Colon, Arrow, At,
    Bang, Tilde, PlusPlus, MinusMinus,
    Eq, PlusEq, MinusEq, StarEq, StarStarEq, SlashEq, PercentEq, ShlEq, ShrEq, UShrEq,
    AmpEq, BarEq, CaretEq, AmpAmpEq, BarBarEq, QuestionQuestionEq,
    QuestionQuestion, BarBar, AmpAmp, Bar, Caret, Amp, EqEq, BangEq, EqEqEq, BangEqEq,
    Lt, Gt, LtEq, GtEq, Shl, Shr, UShr, Plus, Minus, Star, Slash, Percent, StarStar,
    Num, BigInt, Str, Regex, Template, TemplateHead, PrivateName, JsxText,
    Ident,
    Abstract, Accessor, Any, As, Asserts, Async, Bigint, Boolean, Component, Constructor,
    Declare, Eval, From, Get, Global, Hook, Infer, Intrinsic, Is, Keyof, Module, Namespace,
    Never, Number, Object, Of, Out, Override, Readonly, Require, Satisfies, Set, String,
    Symbol, Type, Undefined, Unique, UnknownWord, Using,
    Arguments, Await, Implements, Interface, Let, Package, Private, Protected, Public, Static, Yield,
    Break, Case, Catch, Class, Const, Continue, Debugger, Default, Delete, Do, Else, Enum, Export,
    Extends, False, Finally, For, Function, If, Import, In, Instanceof, New, Null, Return, Super,
    Switch, This, Throw, True, Try, Typeof, Var, Void, While, With,

    /// Can follow a `.` or be the key of a property.
    fn isWord(): bool { return @intFromEnum(_) >= @intFromEnum(TokenKind.Ident); }

    /// Can be the name of a variable anywhere.
    fn isIdentifier(): bool {
        const v = @intFromEnum(_);
        return v >= @intFromEnum(TokenKind.Ident) && v <= @intFromEnum(TokenKind.Using);
    }

    /// No expression continues with it.
    fn endsExpression(): bool {
        return switch (_) {
            .CloseBrace, .CloseParen, .CloseBracket, .Semicolon, .Comma, .Colon => true,
            else => false,
        };
    }

    fn isAssignment(): bool {
        const v = @intFromEnum(_);
        return v >= @intFromEnum(TokenKind.Eq) && v <= @intFromEnum(TokenKind.QuestionQuestionEq);
    }
}

/// The comments name the fields of `Node` that a kind uses: `a`, `b`, `c`, `d` and `[list]`.
pub enum K: u8 {
    None,
    // Expressions
    Ident, PrivateName, This, Super, Null, Bool, Num, BigInt, Str, Regex,
    /// `import.meta`, `new.target`
    Meta,
    /// `[text, expression, text, ..]`
    Template,
    /// tag, type arguments, template
    Tagged,
    Array, Object,
    /// name, type parameters, return type, body, and the `Params` in `list`
    Fn, Arrow,
    /// name, type parameters, `Extends`, `ClassBody`, `[implements]`
    Class,
    Unary, Update, Binary, Logical, Seq, Assign, Cond,
    /// callee, type arguments, `Args`
    Call, New,
    /// `c` is the `Args`
    ImportCall,
    Dot, Index, NonNull, As, Satisfies, Await, Yield, Spread, Hole,
    /// `JsxOpening`, closing name, `[children]`
    Jsx,
    // Parts of expressions
    /// With its delimiters.
    Quasi, Args, Params,
    /// pattern, type, default, `Decorators`
    Param,
    /// key, value. `op` is `Colon`, `Ident` for shorthand, or `OpenParen`/`Get`/`Set` for `Fn`.
    Prop, ObjectPattern, ArrayPattern,
    /// key, value. `op` is `Colon`, or `Ident` for a shorthand, which only has a value.
    PatternProp, AssignPattern, Rest,
    /// expression, type arguments
    Extends, ClassBody,
    /// key, type, value, `Decorators`
    Field,
    /// key, `Fn`, and `d` is the `Decorators`. `op` is `OpenParen`, `Get`, `Set` or `Constructor`.
    Method, StaticBlock,
    /// `[expressions]`, each of which is right after its `@`
    Decorators,
    /// name, type arguments, `[attributes]`
    JsxOpening, JsxName, JsxAttr, JsxSpreadAttr, JsxContainer, JsxText, JsxStr,
    // Statements
    Directive, ExprStmt, Var,
    /// pattern, type, value
    Declarator,
    If, For, ForIn, ForOf, While, DoWhile, Return, Throw, Break, Continue, Debugger,
    /// label, statement
    Labeled,
    /// `Decorators`, and a class or the export of a class
    Decorated,
    Empty, Block,
    /// The block of a function
    Body, Switch, Case,
    /// block, `Catch`, block
    Try,
    /// `Param`, block
    Catch,
    /// default, namespace, `Specifiers`, source, `[value of the type attribute]`
    Import,
    /// `c` is the `Specifiers`, `d` the source
    ExportNamed,
    /// name, and `d` is the source
    ExportAll, ExportDefault,
    /// `export` before a declaration
    Export, Specifiers,
    /// name, alias
    Specifier,
    /// name, type parameters, type
    TypeAlias,
    /// name, type parameters, `TypeBody`, `[extends]`
    Interface, Enum, EnumMember,
    /// `namespace`, `module` and `declare global`: name, `ModuleBlock`
    Module, ModuleBlock,
    // Types
    TypeKeyword,
    /// name, type arguments
    TypeRef, QualifiedName, TypeArgs, TypeParams,
    /// name, constraint, default
    TypeParam, TypeLiteral,
    /// The body of an interface
    TypeBody,
    /// key, type
    PropertySignature,
    /// key, `Fn`. `op` is `OpenParen`, `Get` or `Set`.
    MethodSignature,
    /// `b` is the `Fn`. `op` is `New` for a construct signature.
    CallSignature,
    /// `Param`, type
    IndexSignature,
    /// name, constraint, `as` type, type
    Mapped, Tuple,
    /// name, type
    NamedElement, OptionalType, RestType, ArrayType, IndexedAccess, Union, Intersection,
    /// Like `Fn`. `op` is `New` for a constructor type.
    FnType, Conditional,
    /// `TypeParam`
    Infer, TypeOperator,
    /// name, type arguments
    TypeQuery,
    /// `Args`, name, type arguments
    ImportType,
    /// A string, number or boolean in `a`
    LiteralType, TemplateType,
    /// name, type
    Predicate,

    fn isType(): bool { return @intFromEnum(_) >= @intFromEnum(K.TypeKeyword); }
}

pub struct Flag {
    static const PARENS: u32 = 1;
    /// There's a line break between its first and its last token.
    static const MULTILINE: u32 = 1 << 1;
    /// There's a comment between its first and its last token.
    static const COMMENT: u32 = 1 << 2;
    /// A statement with something that isn't handled here, not counting the statement lists inside it.
    static const UNSURE: u32 = 1 << 3;
    /// Part of the left side of a destructuring assignment.
    static const TARGET: u32 = 1 << 4;
    /// `?.`, or the `?` after a name
    static const OPTIONAL: u32 = 1 << 5;
    /// A member or a call at or after a `?.`
    static const CHAIN: u32 = 1 << 6;
    static const COMPUTED: u32 = 1 << 7;
    static const ASYNC: u32 = 1 << 8;
    static const STAR: u32 = 1 << 9;
    static const ESCAPE: u32 = 1 << 10;
    static const PREFIX: u32 = 1 << 11;
    static const TYPE_ONLY: u32 = 1 << 12;
    static const DEFINITE: u32 = 1 << 13;
    static const DECLARE: u32 = 1 << 14;
    static const PUBLIC: u32 = 1 << 15;
    static const PROTECTED: u32 = 1 << 16;
    static const PRIVATE: u32 = 1 << 17;
    static const STATIC: u32 = 1 << 18;
    static const ABSTRACT: u32 = 1 << 19;
    static const OVERRIDE: u32 = 1 << 20;
    static const READONLY: u32 = 1 << 21;
    static const CONST: u32 = 1 << 22;
    static const REST: u32 = 1 << 23;
    /// A function or class that's a statement, or follows `export default`
    static const DECLARATION: u32 = 1 << 24;
    static const TRAILING_COMMA: u32 = 1 << 25;
    static const SELF_CLOSING: u32 = 1 << 26;
    static const ASSERTS: u32 = 1 << 27;
    static const TYPEOF: u32 = 1 << 28;
    static const IN: u32 = 1 << 29;
    static const OUT: u32 = 1 << 30;
    /// Without this, `MULTILINE` and `COMMENT`, it's certain to be printed as it is if it fits on the line.
    static const ODD: u32 = 1 << 31;
    static const ACCESSIBILITY: u32 = PUBLIC | PROTECTED | PRIVATE;
}

pub struct Node {
    kind: K = .None,
    op: TokenKind = .Unknown,
    len: u16 = 0,
    flags: u32 = 0,
    /// Without parentheses.
    start: u32 = 0,
    end: u32 = 0,
    a: Id = NONE,
    b: Id = NONE,
    c: Id = NONE,
    d: Id = NONE,
    list: u32 = 0,
    parent: Id = NONE,

    static fn none(): Node { return Node{}; }

    fn has(flags: u32): bool { return (_.flags & flags) != 0; }

    /// The `Params` of a function.
    fn params(): Id { return _.list; }
}

pub const NODE_NONE: Node = Node{};

pub struct Tree {
    nodes: OwnedList<Node>,
    lists: OwnedList<Id>,

    static fn init(): Tree {
        return Tree{
            nodes: OwnedList<Node>.init(),
            lists: OwnedList<Id>.init(),
        };
    }

    ~init() {
        _.nodes.~init();
        _.lists.~init();
    }

    fn clear(*_) {
        _.nodes.clear();
        _.nodes.push(NODE_NONE);
        _.lists.clear();
    }

    fn node(id: Id): Node {
        if (n := _.nodes.get(id as usize)) return n;
        return NODE_NONE;
    }

    fn kind(id: Id): K { return _.node(id).kind; }

    fn list(id: Id): []const Id { return _.listOf(_.node(id)); }

    fn listOf(target: Node): []const Id {
        const start = target.list as usize;
        const end = start + (target.len as usize);
        const all = _.lists.slice();
        if (start > all.len || end > all.len) { let empty: [0]Id = undefined; return empty[0..0]; }
        return all[start..end];
    }

    fn isFunctionComposition(args: []const Id): bool {
        if (args.len <= 1) return false;
        let has_seen_function = false;
        for (argument of args) {
            let cur = _.node(argument);
            switch (cur.kind) {
                .Fn, .Arrow => {
                    if (has_seen_function) return true;
                    has_seen_function = true;
                },
                .Call, .NonNull => {
                    while (cur.kind == .NonNull) { cur = _.node(cur.a); }
                    if (cur.kind == .Call) {
                        for (it of _.list(cur.c)) {
                            const k = _.kind(it);
                            if (k == .Fn || k == .Arrow) return true;
                        }
                    }
                },
                else => {},
            }
        }
        return false;
    }

    fn shouldBreakArray(elements: []const Id): bool {
        if (elements.len < 2) return false;
        const first_kind = _.kind(elements[0]);
        if (first_kind != .Array && first_kind != .Object) return false;
        for (it of elements) {
            if (_.kind(it) != first_kind || _.node(it).len < 2) return false;
        }
        return true;
    }

    /// For the type parameters, parameters and return type of an arrow function.
    fn canAvoidParentheses(type_params: Id, params: Id, ty: Id): bool {
        if (type_params != NONE || ty != NONE) return false;
        const items = _.list(params);
        if (items.len != 1) return false;
        const param = _.node(items[0]);
        return (param.flags & (Flag.REST | Flag.OPTIONAL)) == 0
            && param.b == NONE && param.c == NONE && _.kind(param.a) == .Ident;
    }
}
