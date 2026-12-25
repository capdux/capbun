// Source: bun-v1.5.0 src/css/rules/known.rs | Eco: decouple
//! An at-rule of which only the shape is known: its block is a list of declarations.

import std from "std";
import pt from "../properties/property_table.cp";

const Property = pt.Property;
const PropertyId = pt.PropertyId;
const CustomPropertyName = pt.CustomPropertyName;
const Printer = pt.Printer;
const PrintErr = pt.PrintErr;

pub err ParseError { AtRuleInvalid, UnexpectedToken, ExpectedColon, ExpectedCurlyBlock }
pub struct Location { source_index: u32 = 0, line: u32 = 0, column: u32 = 0 }

pub struct TokenList {
    raw: []const u8 = "",
    static fn init(): TokenList { return TokenList{ raw: "" }; }
    fn isEmpty(): bool { return _.raw.len == 0; }
    fn deepClone(): TokenList { return _; }
    fn toCss(dest: *Printer): void!PrintErr { dest.writeStr(_.raw)?; }
}

pub union(enum) Token { Semicolon, Ident: []const u8, AtKeyword: []const u8, Other }

pub struct Parser {
    tokens: []const Token,
    pos: usize = 0,
    fn next(*_): Token? {
        if (_.pos >= _.tokens.len) return null;
        const tok = _.tokens[_.pos];
        _.pos += 1;
        return tok;
    }
    fn expectColon(*_): void!ParseError {}
    fn expectCurlyBracketBlock(*_): void!ParseError {}
    fn parseValueUntilSemicolon(*_, id: PropertyId): Property!ParseError { return Property.parsed(id, ""); }
}

pub union(enum) Item {
    Declaration: Property,
    Rule: KnownAtRule,
    fn deepClone(): Item {
        return switch (_) {
            .Declaration d => Item{ Declaration: d.deepClone() },
            .Rule r => Item{ Rule: r.deepClone() },
        };
    }
    ~init() { switch (_) { .Rule *r => r.~init(), .Declaration => {} } }
}

/// Owned RAII list of `Item` with deterministic cleanup (`~init()`).
pub struct ItemList {
    ptr: [*]Item! = undefined, len_val: usize = 0, cap_val: usize = 0,
    static fn init(): ItemList { return ItemList{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn slice(): []const Item {
        if (_.len_val == 0) { let empty: [0]Item = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn push(*_, move item: Item) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(Item, new_cap) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { _.ptr[_.len_val] = move item; }
        _.len_val += 1;
    }
    ~init() {
        if (_.cap_val > 0) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) { unsafe { _.ptr[i].~init(); } }
            unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); }
            _.cap_val = 0; _.len_val = 0;
        }
    }
}

enum Contents { Properties, Descriptors, DescriptorsAndRules }

/// An at-rule of which only the shape is known: its block is a list of declarations.
pub struct KnownAtRule {
    name: []const u8, prelude: TokenList, items: ItemList, loc: Location,

    static fn parseBlock(name: []const u8, input: *Parser, loc: Location): KnownAtRule!ParseError {
        let contents: Contents = .Properties;
        if (pt.eqlIgnoreCaseAscii(name, "font-feature-values")) { contents = .DescriptorsAndRules; }
        else if (pt.eqlIgnoreCaseAscii(name, "position-try")) { contents = .Properties; }
        else if (pt.eqlIgnoreCaseAscii(name, "view-transition")) { contents = .Descriptors; }
        else return error.AtRuleInvalid;
        return KnownAtRule.parseItems(name, contents, input, loc);
    }

    static fn parseItems(name: []const u8, contents: Contents, input: *Parser, loc: Location): KnownAtRule!ParseError {
        let items = ItemList.init();
        while (token := input.next()) {
            switch (token) {
                .Semicolon => {},
                .Ident prop_name => {
                    input.expectColon()?;
                    const id = if (contents == .Properties) PropertyId.fromString(prop_name) else PropertyId.custom(CustomPropertyName.fromStr(prop_name));
                    items.push(Item{ Declaration: input.parseValueUntilSemicolon(id)? });
                },
                .AtKeyword sub_name => {
                    if (contents != .DescriptorsAndRules) return error.UnexpectedToken;
                    input.expectCurlyBracketBlock()?;
                    let nested = KnownAtRule.parseItems(sub_name, .Descriptors, input, loc)?;
                    items.push(Item{ Rule: move nested });
                },
                .Other => return error.UnexpectedToken,
            }
        }
        return KnownAtRule{ name: name, prelude: TokenList.init(), items: move items, loc: loc };
    }

    fn toCss(dest: *Printer): void!PrintErr {
        dest.writeChar('@')?; dest.serializeIdentifier(_.name)?;
        if (!_.prelude.isEmpty()) { dest.writeChar(' ')?; _.prelude.toCss(dest)?; }
        dest.whitespace()?; dest.writeChar('{')?;
        const list = _.items.slice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            dest.newline()?;
            switch (list[i]) {
                .Rule r => r.toCss(dest)?,
                .Declaration prop => { prop.toCss(dest, false)?; if (!dest.minify || i + 1 < list.len) dest.writeChar(';')?; },
            }
        }
        dest.newline()?; dest.writeChar('}')?;
    }

    fn deepClone(): KnownAtRule {
        let cloned = ItemList.init();
        for (item of _.items.slice()) { cloned.push(item.deepClone()); }
        return KnownAtRule{ name: _.name, prelude: _.prelude.deepClone(), items: move cloned, loc: _.loc };
    }
    ~init() { _.items.~init(); }
}
