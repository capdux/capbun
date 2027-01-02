pub fn ParseSuffix(
    comptime parser_feature__typescript: bool,
    comptime parser_feature__jsx: JSXTransformType,
    comptime parser_feature__scan_only: bool,
): type {
    return struct {
        const P = js_parser.NewParser_(parser_feature__typescript, parser_feature__jsx, parser_feature__scan_only);
        const is_typescript_enabled = P.is_typescript_enabled;
        type OptOptionalChain = OptionalChain?;

        static fn handleTypescriptAs(p: *P, level: Level): anyerror!Continuation {
            if (is_typescript_enabled && level.lt(.compare) && !p.lexer.has_newline_before && (p.lexer.isContextualKeyword("as") || p.lexer.isContextualKeyword("satisfies"))) {
                p.lexer.next()?;
                p.skipTypeScriptType(.lowest)?;

                // These tokens are not allowed to follow a cast expression. This isn't
                // an outright error because it may be on a new line, in which case it's
                // the start of a new expression when it's after a cast:
                //
                //   x = y as z
                //   (something);
                //
                switch (p.lexer.token) {
                    .t_plus_plus,
                    .t_minus_minus,
                    .t_no_substitution_template_literal,
                    .t_template_head,
                    .t_open_paren,
                    .t_open_bracket,
                    .t_question_dot
                    => {
                        p.forbid_suffix_after_as_loc = p.lexer.loc();
                        return Continuation.done;
                    },
                    else => {},
                }

                if (p.lexer.token.isAssign()) {
                    p.forbid_suffix_after_as_loc = p.lexer.loc();
                    return Continuation.done;
                }
                return Continuation.next;
            }
            return Continuation.done;
        }

        static fn t_dot(p: *P, optional_chain: *OptOptionalChain, old_optional_chain: OptionalChain?, left: *Expr): anyerror!Continuation {
            p.lexer.next()?;
            const target = left.*;

            if (p.lexer.token == .t_private_identifier && p.allow_private_identifiers) {
                // "a.#b"
                // "a?.b.#c"
                switch (left.data) {
                    .e_super => {
                        p.lexer.expected(.t_identifier)?;
                    },
                    else => {},
                }

                const name = p.lexer.identifier;
                const name_loc = p.lexer.loc();
                p.lexer.next()?;
                const ref_ = p.storeNameInRef(name) catch unreachable;
                left.* = p.newExpr(E.Index{
                    target: target,
                    index: p.newExpr(
                        E.PrivateIdentifier{
                            @"ref": ref_,
                        },
                        name_loc,
                    ),
                    optional_chain: old_optional_chain,
                }, left.loc);
            } else {
                // "a.b"
                // "a?.b.c"
                if (!p.lexer.isIdentifierOrKeyword()) {
                    p.lexer.expect(.t_identifier)?;
                }

                const name = p.lexer.identifier;
                const name_loc = p.lexer.loc();
                p.lexer.next()?;

                left.* = p.newExpr(
                    E.Dot{
                        target: target,
                        name: name,
                        name_loc: name_loc,
                        optional_chain: old_optional_chain,
                    },
                    left.loc,
                );
            }
            optional_chain.* = old_optional_chain;
            return Continuation.next;
        }
        static fn t_question_dot(p: *P, level: Level, optional_chain: *OptOptionalChain, left: *Expr): anyerror!Continuation {
            p.lexer.next()?;
            let optional_start: OptionalChain? = OptionalChain.start;

            // Remove unnecessary optional chains
            if (p.options.features.minify_syntax) {
                const result = SideEffects.toNullOrUndefined(p, left.data);
                if (result.ok && !result.value) {
                    optional_start = null;
                }
            }

            switch (p.lexer.token) {
                .t_open_bracket => {
                    // "a?.[b]"
                    p.lexer.next()?;

                    // allow "in" inside the brackets;
                    const old_allow_in = p.allow_in;
                    p.allow_in = true;

                    const index = p.parseExpr(.lowest)?;

                    p.allow_in = old_allow_in;

                    p.lexer.expect(.t_close_bracket)?;
                    left.* = p.newExpr(
                        E.Index{ target: left.*, index: index, optional_chain: optional_start },
                        left.loc,
                    );
                },

                .t_open_paren => {
                    // "a?.()"
                    if (level.gte(.call)) {
                        return Continuation.done;
                    }

                    const open_paren_loc = p.lexer.loc();
                    const list_loc = p.parseCallArgs()?;
                    left.* = p.newExpr(E.Call{
                        target: left.*,
                        args: list_loc.list,
                        open_paren_loc: open_paren_loc,
                        close_paren_loc: list_loc.loc,
                        optional_chain: optional_start,
                    }, left.loc);
                },
                .t_less_than, .t_less_than_less_than => {
                    // "a?.<T>()"
                    if (comptime !is_typescript_enabled) {
                        p.lexer.expected(.t_identifier)?;
                        return error.SyntaxError;
                    }

                    * = p.skipTypeScriptTypeArguments(false)?;
                    if (p.lexer.token != .t_open_paren) {
                        p.lexer.expected(.t_open_paren)?;
                    }

                    if (level.gte(.call)) {
                        return Continuation.done;
                    }

                    const open_paren_loc = p.lexer.loc();
                    const list_loc = p.parseCallArgs()?;
                    left.* = p.newExpr(E.Call{
                        target: left.*,
                        args: list_loc.list,
                        open_paren_loc: open_paren_loc,
                        close_paren_loc: list_loc.loc,
                        optional_chain: optional_start,
                    }, left.loc);
                },
                else => {
                    if (p.lexer.token == .t_private_identifier && p.allow_private_identifiers) {
                        // "a?.#b"
                        const name = p.lexer.identifier;
                        const name_loc = p.lexer.loc();
                        p.lexer.next()?;
                        const ref_ = p.storeNameInRef(name) catch unreachable;
                        left.* = p.newExpr(E.Index{
                            target: left.*,
                            index: p.newExpr(
                                E.PrivateIdentifier{
                                    @"ref": ref_,
                                },
                                name_loc,
                            ),
                            optional_chain: optional_start,
                        }, left.loc);
                    } else {
                        // "a?.b"
                        if (!p.lexer.isIdentifierOrKeyword()) {
                            p.lexer.expect(.t_identifier)?;
                        }
                        const name = p.lexer.identifier;
                        const name_loc = p.lexer.loc();
                        p.lexer.next()?;

                        left.* = p.newExpr(E.Dot{
                            target: left.*,
                            name: name,
                            name_loc: name_loc,
                            optional_chain: optional_start,
                        }, left.loc);
                    }
                },
            }

            // Only continue if we have started
            if ((optional_start ?? .continuation) == .start) {
                optional_chain.* = .continuation;
            }

            return Continuation.next;
        }
        static fn t_no_substitution_template_literal(p: *P, _: Level, _: *OptOptionalChain, old_optional_chain: OptionalChain?, left: *Expr): anyerror!Continuation {
            if (old_optional_chain != null) {
                p.log.addRangeError(p.source, p.lexer.range(), "Template literals cannot have an optional chain as a tag") catch unreachable;
            }
            // p.markSyntaxFeature(compat.TemplateLiteral, p.lexer.Range());
            const head = p.lexer.rawTemplateContents();
            const head_loc = p.lexer.loc();
            p.lexer.next()?;

            left.* = p.newExpr(E.Template{
                tag: left.*,
                head: { raw: head },
                head_loc: head_loc,
            }, left.loc);
            return Continuation.next;
        }
        static fn t_template_head(p: *P, _: Level, _: *OptOptionalChain, old_optional_chain: OptionalChain?, left: *Expr): anyerror!Continuation {
            if (old_optional_chain != null) {
                p.log.addRangeError(p.source, p.lexer.range(), "Template literals cannot have an optional chain as a tag") catch unreachable;
            }
            // p.markSyntaxFeature(compat.TemplateLiteral, p.lexer.Range());
            const head = p.lexer.rawTemplateContents();
            const head_loc = p.lexer.loc();
            const partsGroup = p.parseTemplateParts(true)?;
            const tag = left.*;
            left.* = p.newExpr(E.Template{
                tag: tag,
                head: { raw: head },
                head_loc: head_loc,
                parts: partsGroup,
            }, left.loc);
            return Continuation.next;
        }
        static fn t_open_bracket(p: *P, optional_chain: *OptOptionalChain, old_optional_chain: OptionalChain?, left: *Expr, flags: Expr.EFlags): anyerror!Continuation {
            // When parsing a decorator, ignore EIndex expressions since they may be
            // part of a computed property:
            //
            //   class Foo {
            //     @foo ['computed']() {}
            //   }
            //
            // This matches the behavior of the TypeScript compiler.
            if (flags == .ts_decorator) {
                return Continuation.done;
            }

            p.lexer.next()?;

            // Allow "in" inside the brackets
            const old_allow_in = p.allow_in;
            p.allow_in = true;

            const index = p.parseExpr(.lowest)?;

            p.allow_in = old_allow_in;

            p.lexer.expect(.t_close_bracket)?;

            left.* = p.newExpr(E.Index{
                target: left.*,
                index: index,
                optional_chain: old_optional_chain,
            }, left.loc);
            optional_chain.* = old_optional_chain;
            return Continuation.next;
        }
        static fn t_open_paren(p: *P, level: Level, optional_chain: *OptOptionalChain, old_optional_chain: OptionalChain?, left: *Expr): anyerror!Continuation {
            if (level.gte(.call)) {
                return Continuation.done;
            }

            const open_paren_loc = p.lexer.loc();
            const list_loc = p.parseCallArgs()?;
            left.* = p.newExpr(
                E.Call{
                    target: left.*,
                    args: list_loc.list,
                    open_paren_loc: open_paren_loc,
                    close_paren_loc: list_loc.loc,
                    optional_chain: old_optional_chain,
                },
                left.loc,
            );
            optional_chain.* = old_optional_chain;
            return Continuation.next;
        }
        static fn t_question(p: *P, level: Level, errors: (*DeferredErrors)?, left: *Expr): anyerror!Continuation {
            if (level.gte(.conditional)) {
                return Continuation.done;
            }
            p.lexer.next()?;

            // Stop now if we're parsing one of these:
            // "(a?) => {}"
            // "(a?: b) => {}"
            // "(a?, b?) => {}"
            if (is_typescript_enabled && left.loc.start == p.latest_arrow_arg_loc.start && (p.lexer.token == .t_colon ||
                p.lexer.token == .t_close_paren || p.lexer.token == .t_comma))
            {
                if (errors == null) {
                    p.lexer.unexpected()?;
                    return error.SyntaxError;
                }
                errors.?.invalid_expr_after_question = p.lexer.range();
                return Continuation.done;
            }

            const ternary = p.newExpr(E.If{
                test_: left.*,
                yes: undefined,
                no: undefined,
            }, left.loc);

            // Allow "in" in between "?" and ":"
            const old_allow_in = p.allow_in;
            const old_in_ternary_yes = p.in_ternary_yes;
            p.allow_in = true;
            p.in_ternary_yes = true;

            // condition ? yes : no
            //             ^
            p.parseExprWithFlags(.comma, .none, &ternary.data.e_if.yes)?;

            p.allow_in = old_allow_in;
            p.in_ternary_yes = old_in_ternary_yes;

            // condition ? yes : no
            //                 ^
            p.lexer.expect(.t_colon)?;

            // condition ? yes : no
            //                   ^
            p.parseExprWithFlags(.comma, .none, &ternary.data.e_if.no)?;

            // condition ? yes : no
            //                     ^

            left.* = ternary;
            return Continuation.next;
        }
        static fn t_exclamation(p: *P, optional_chain: *OptOptionalChain, old_optional_chain: OptionalChain?): anyerror!Continuation {
            // Skip over TypeScript non-null assertions
            if (p.lexer.has_newline_before) {
                return Continuation.done;
            }

            if (!is_typescript_enabled) {
                p.lexer.unexpected()?;
                return error.SyntaxError;
            }

            p.lexer.next()?;
            optional_chain.* = old_optional_chain;

            return Continuation.next;
        }
        static fn t_minus_minus(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (p.lexer.has_newline_before || level.gte(.postfix)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Unary{ op: .un_post_dec, value: left.* }, left.loc);
            return Continuation.next;
        }
        static fn t_plus_plus(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (p.lexer.has_newline_before || level.gte(.postfix)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Unary{ op: .un_post_inc, value: left.* }, left.loc);
            return Continuation.next;
        }
        static fn t_comma(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.comma)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_comma, left: left.*, right: p.parseExpr(.comma)? }, left.loc);
            return Continuation.next;
        }
        static fn t_plus(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.add)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_add, left: left.*, right: p.parseExpr(.add)? }, left.loc);
            return Continuation.next;
        }
        static fn t_plus_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.assign)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_add_assign, left: left.*, right: p.parseExpr(@as(Op.Level, @enumFromInt(@intFromEnum(Op.Level.assign) - 1)))? }, left.loc);
            return Continuation.next;
        }
        static fn t_minus(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.add)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_sub, left: left.*, right: p.parseExpr(.add)? }, left.loc);
            return Continuation.next;
        }
        static fn t_minus_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.assign)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_sub_assign, left: left.*, right: p.parseExpr(Op.Level.sub(Op.Level.assign, 1))? }, left.loc);
            return Continuation.next;
        }
        static fn t_asterisk(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.multiply)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_mul, left: left.*, right: p.parseExpr(.multiply)? }, left.loc);
            return Continuation.next;
        }
        static fn t_asterisk_asterisk(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.exponentiation)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_pow, left: left.*, right: p.parseExpr(Op.Level.exponentiation.sub(1))? }, left.loc);
            return Continuation.next;
        }
        static fn t_asterisk_asterisk_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.assign)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_pow_assign, left: left.*, right: p.parseExpr(Op.Level.assign.sub(1))? }, left.loc);
            return Continuation.next;
        }
        static fn t_asterisk_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.assign)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_mul_assign, left: left.*, right: p.parseExpr(Op.Level.assign.sub(1))? }, left.loc);
            return Continuation.next;
        }
        static fn t_percent(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.multiply)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_rem, left: left.*, right: p.parseExpr(Op.Level.multiply)? }, left.loc);
            return Continuation.next;
        }
        static fn t_percent_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.assign)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_rem_assign, left: left.*, right: p.parseExpr(Level.assign.sub(1))? }, left.loc);
            return Continuation.next;
        }
        static fn t_slash(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.multiply)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_div, left: left.*, right: p.parseExpr(Level.multiply)? }, left.loc);
            return Continuation.next;
        }
        static fn t_slash_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.assign)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_div_assign, left: left.*, right: p.parseExpr(Level.assign.sub(1))? }, left.loc);
            return Continuation.next;
        }
        static fn t_equals_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.equals)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_loose_eq, left: left.*, right: p.parseExpr(Level.equals)? }, left.loc);
            return Continuation.next;
        }
        static fn t_exclamation_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.equals)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_loose_ne, left: left.*, right: p.parseExpr(Level.equals)? }, left.loc);
            return Continuation.next;
        }
        static fn t_equals_equals_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.equals)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_strict_eq, left: left.*, right: p.parseExpr(Level.equals)? }, left.loc);
            return Continuation.next;
        }
        static fn t_exclamation_equals_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.equals)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_strict_ne, left: left.*, right: p.parseExpr(Level.equals)? }, left.loc);
            return Continuation.next;
        }
        static fn t_less_than(p: *P, level: Level, optional_chain: *OptOptionalChain, old_optional_chain: OptionalChain?, left: *Expr): anyerror!Continuation {
            // TypeScript allows type arguments to be specified with angle brackets
            // inside an expression. Unlike in other languages, this unfortunately
            // appears to require backtracking to parse.
            if (is_typescript_enabled && p.trySkipTypeScriptTypeArgumentsWithBacktracking()) {
                optional_chain.* = old_optional_chain;
                return Continuation.next;
            }

            if (level.gte(.compare)) {
                return Continuation.done;
            }
            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_lt, left: left.*, right: p.parseExpr(.compare)? }, left.loc);
            return Continuation.next;
        }
        static fn t_less_than_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.compare)) {
                return Continuation.done;
            }
            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_le, left: left.*, right: p.parseExpr(.compare)? }, left.loc);
            return Continuation.next;
        }
        static fn t_greater_than(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.compare)) {
                return Continuation.done;
            }
            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_gt, left: left.*, right: p.parseExpr(.compare)? }, left.loc);
            return Continuation.next;
        }
        static fn t_greater_than_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.compare)) {
                return Continuation.done;
            }
            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_ge, left: left.*, right: p.parseExpr(.compare)? }, left.loc);
            return Continuation.next;
        }
        static fn t_less_than_less_than(p: *P, level: Level, optional_chain: *OptOptionalChain, old_optional_chain: OptionalChain?, left: *Expr): anyerror!Continuation {
            // TypeScript allows type arguments to be specified with angle brackets
            // inside an expression. Unlike in other languages, this unfortunately
            // appears to require backtracking to parse.
            if (is_typescript_enabled && p.trySkipTypeScriptTypeArgumentsWithBacktracking()) {
                optional_chain.* = old_optional_chain;
                return Continuation.next;
            }

            if (level.gte(.shift)) {
                return Continuation.done;
            }
            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_shl, left: left.*, right: p.parseExpr(.shift)? }, left.loc);
            return Continuation.next;
        }
        static fn t_less_than_less_than_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.assign)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_shl_assign, left: left.*, right: p.parseExpr(Level.assign.sub(1))? }, left.loc);
            return Continuation.next;
        }
        static fn t_greater_than_greater_than(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.shift)) {
                return Continuation.done;
            }
            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_shr, left: left.*, right: p.parseExpr(.shift)? }, left.loc);
            return Continuation.next;
        }
        static fn t_greater_than_greater_than_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.assign)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_shr_assign, left: left.*, right: p.parseExpr(Level.assign.sub(1))? }, left.loc);
            return Continuation.next;
        }
        static fn t_greater_than_greater_than_greater_than(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.shift)) {
                return Continuation.done;
            }
            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_u_shr, left: left.*, right: p.parseExpr(.shift)? }, left.loc);
            return Continuation.next;
        }
        static fn t_greater_than_greater_than_greater_than_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.assign)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_u_shr_assign, left: left.*, right: p.parseExpr(Level.assign.sub(1))? }, left.loc);
            return Continuation.next;
        }
        static fn t_question_question(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.nullish_coalescing)) {
                return Continuation.done;
            }
            p.lexer.next()?;
            const prev = left.*;
            left.* = p.newExpr(E.Binary{ op: .bin_nullish_coalescing, left: prev, right: p.parseExpr(.nullish_coalescing)? }, left.loc);
            return Continuation.next;
        }
        static fn t_question_question_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.assign)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_nullish_coalescing_assign, left: left.*, right: p.parseExpr(Level.assign.sub(1))? }, left.loc);
            return Continuation.next;
        }
        static fn t_bar_bar(p: *P, level: Level, left: *Expr, flags: Expr.EFlags): anyerror!Continuation {
            if (level.gte(.logical_or)) {
                return Continuation.done;
            }

            // Prevent "||" inside "??" from the right
            if (level.eql(.nullish_coalescing)) {
                p.lexer.unexpected()?;
                return error.SyntaxError;
            }

            p.lexer.next()?;
            const right = p.parseExpr(.logical_or)?;
            left.* = p.newExpr(E.Binary{ op: Op.Code.bin_logical_or, left: left.*, right: right }, left.loc);

            if (level.lt(.nullish_coalescing)) {
                p.parseSuffix(left, Level.nullish_coalescing.addF(1), null, flags)?;

                if (p.lexer.token == .t_question_question) {
                    p.lexer.unexpected()?;
                    return error.SyntaxError;
                }
            }
            return Continuation.next;
        }
        static fn t_bar_bar_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.assign)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_logical_or_assign, left: left.*, right: p.parseExpr(Level.assign.sub(1))? }, left.loc);
            return Continuation.next;
        }
        static fn t_ampersand_ampersand(p: *P, level: Level, left: *Expr, flags: Expr.EFlags): anyerror!Continuation {
            if (level.gte(.logical_and)) {
                return Continuation.done;
            }

            // Prevent "&&" inside "??" from the right
            if (level.eql(.nullish_coalescing)) {
                p.lexer.unexpected()?;
                return error.SyntaxError;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_logical_and, left: left.*, right: p.parseExpr(.logical_and)? }, left.loc);

            // Prevent "&&" inside "??" from the left
            if (level.lt(.nullish_coalescing)) {
                p.parseSuffix(left, Level.nullish_coalescing.addF(1), null, flags)?;

                if (p.lexer.token == .t_question_question) {
                    p.lexer.unexpected()?;
                    return error.SyntaxError;
                }
            }
            return Continuation.next;
        }
        static fn t_ampersand_ampersand_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.assign)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_logical_and_assign, left: left.*, right: p.parseExpr(Level.assign.sub(1))? }, left.loc);
            return Continuation.next;
        }
        static fn t_bar(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.bitwise_or)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_bitwise_or, left: left.*, right: p.parseExpr(.bitwise_or)? }, left.loc);
            return Continuation.next;
        }
        static fn t_bar_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.assign)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_bitwise_or_assign, left: left.*, right: p.parseExpr(Level.assign.sub(1))? }, left.loc);
            return Continuation.next;
        }
        static fn t_ampersand(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.bitwise_and)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_bitwise_and, left: left.*, right: p.parseExpr(.bitwise_and)? }, left.loc);
            return Continuation.next;
        }
        static fn t_ampersand_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.assign)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_bitwise_and_assign, left: left.*, right: p.parseExpr(Level.assign.sub(1))? }, left.loc);
            return Continuation.next;
        }
        static fn t_caret(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.bitwise_xor)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_bitwise_xor, left: left.*, right: p.parseExpr(.bitwise_xor)? }, left.loc);
            return Continuation.next;
        }
        static fn t_caret_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.assign)) {
                return Continuation.done;
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_bitwise_xor_assign, left: left.*, right: p.parseExpr(Level.assign.sub(1))? }, left.loc);
            return Continuation.next;
        }
        static fn t_equals(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.assign)) {
                return Continuation.done;
            }

            p.lexer.next()?;

            left.* = p.newExpr(E.Binary{ op: .bin_assign, left: left.*, right: p.parseExpr(Level.assign.sub(1))? }, left.loc);
            return Continuation.next;
        }
        static fn t_in(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.compare) || !p.allow_in) {
                return Continuation.done;
            }

            // Warn about "!a in b" instead of "!(a in b)"
            switch (left.data) {
                .e_unary => |unary| {
                    if (unary.op == .un_not) {
                        // TODO:
                        // p.log.addRangeWarning(source: ?Source, r: Range, text: string)
                    }
                },
                else => {},
            }

            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_in, left: left.*, right: p.parseExpr(.compare)? }, left.loc);
            return Continuation.next;
        }
        static fn t_instanceof(p: *P, level: Level, left: *Expr): anyerror!Continuation {
            if (level.gte(.compare)) {
                return Continuation.done;
            }

            // Warn about "!a instanceof b" instead of "!(a instanceof b)". Here's an
            // example of code with this problem: https://github.com/mrdoob/three.js/pull/11182.
            if (!p.options.suppress_warnings_about_weird_code) {
                switch (left.data) {
                    .e_unary => |unary| {
                        if (unary.op == .un_not) {
                            // TODO:
                            // p.log.addRangeWarning(source: ?Source, r: Range, text: string)
                        }
                    },
                    else => {},
                }
            }
            p.lexer.next()?;
            left.* = p.newExpr(E.Binary{ op: .bin_instanceof, left: left.*, right: p.parseExpr(.compare)? }, left.loc);
            return Continuation.next;
        }

        static fn parseSuffix(p: *P, left_and_out: *Expr, level: Level, errors: (*DeferredErrors)?, flags: Expr.EFlags)! {
            let left_value = left_and_out.*;
            // Zig has a bug where it creates a new address to stack locals each & usage.
            const left = &left_value;

            let optional_chain_: OptionalChain? = null;
            const optional_chain = &optional_chain_;
            while (true) {
                if (p.lexer.loc().start == p.after_arrow_body_loc.start) {
                    defer left_and_out.* = left_value;
                    while (p.lexer.token == .t_comma) {
                        if (level.gte(.comma)) {
                            return;
                        }

                        p.lexer.next()?;
                        left.* = p.newExpr(E.Binary{
                            op: .bin_comma,
                            left: left.*,
                            right: p.parseExpr(.comma)?,
                        }, left.loc);
                    }
                    return;
                }

                if (comptime is_typescript_enabled) {
                    // Stop now if this token is forbidden to follow a TypeScript "as" cast
                    if (p.forbid_suffix_after_as_loc.start > -1 && p.lexer.loc().start == p.forbid_suffix_after_as_loc.start) {
                        break;
                    }
                }

                // Reset the optional chain flag by default. That way we won't accidentally
                // treat "c.d" as OptionalChainContinue in "a?.b + c.d".
                const old_optional_chain = optional_chain.*;
                optional_chain.* = null;

                // Each of these tokens are split into a function to conserve
                // stack space. Currently in Zig, the compiler does not reuse
                // stack space between scopes This means that having a large
                // function with many scopes and local variables consumes
                // enormous amounts of stack space.
                const continuation = switch (p.lexer.token) {
                    inline .t_ampersand,
                    .t_ampersand_ampersand_equals,
                    .t_ampersand_equals,
                    .t_asterisk,
                    .t_asterisk_asterisk,
                    .t_asterisk_asterisk_equals,
                    .t_asterisk_equals,
                    .t_bar,
                    .t_bar_bar_equals,
                    .t_bar_equals,
                    .t_caret,
                    .t_caret_equals,
                    .t_comma,
                    .t_equals,
                    .t_equals_equals,
                    .t_equals_equals_equals,
                    .t_exclamation_equals,
                    .t_exclamation_equals_equals,
                    .t_greater_than,
                    .t_greater_than_equals,
                    .t_greater_than_greater_than,
                    .t_greater_than_greater_than_equals,
                    .t_greater_than_greater_than_greater_than,
                    .t_greater_than_greater_than_greater_than_equals,
                    .t_in,
                    .t_instanceof,
                    .t_less_than_equals,
                    .t_less_than_less_than_equals,
                    .t_minus,
                    .t_minus_equals,
                    .t_minus_minus,
                    .t_percent,
                    .t_percent_equals,
                    .t_plus,
                    .t_plus_equals,
                    .t_plus_plus,
                    .t_question_question,
                    .t_question_question_equals,
                    .t_slash,
                    .t_slash_equals
                    => |tag| @field(@This(), @tagName(tag))(p, level, left),
                    .t_exclamation => t_exclamation(p, optional_chain, old_optional_chain),
                    .t_bar_bar => t_bar_bar(p, level, left, flags),
                    .t_ampersand_ampersand => t_ampersand_ampersand(p, level, left, flags),
                    .t_question => t_question(p, level, errors, left),
                    .t_question_dot => t_question_dot(p, level, optional_chain, left),
                    .t_template_head => t_template_head(p, level, optional_chain, old_optional_chain, left),
                    .t_less_than => t_less_than(p, level, optional_chain, old_optional_chain, left),
                    .t_open_paren => t_open_paren(p, level, optional_chain, old_optional_chain, left),
                    .t_no_substitution_template_literal => t_no_substitution_template_literal(p, level, optional_chain, old_optional_chain, left),
                    .t_open_bracket => t_open_bracket(p, optional_chain, old_optional_chain, left, flags),
                    .t_dot => t_dot(p, optional_chain, old_optional_chain, left),
                    .t_less_than_less_than => t_less_than_less_than(p, level, optional_chain, old_optional_chain, left),
                    else => handleTypescriptAs(p, level),
                };

                switch (continuation?) {
                    .next => {},
                    .done => break,
                }
            }

            left_and_out.* = left_value;
        }
    };
}
enum Continuation { next, done }
type string = []const u8;

import bun from "bun";

const js_ast = bun.ast;
const E = js_ast.E;
const Expr = js_ast.Expr;
const OptionalChain = js_ast.OptionalChain;

const Op = js_ast.Op;
const Level = js_ast.Op.Level;

const js_lexer = bun.js_lexer;
const T = js_lexer.T;

const js_parser = bun.js_parser;
const DeferredErrors = js_parser.DeferredErrors;
const JSXTransformType = js_parser.JSXTransformType;
const SideEffects = js_parser.SideEffects;
const TypeScript = js_parser.TypeScript;
const options = js_parser.options;
