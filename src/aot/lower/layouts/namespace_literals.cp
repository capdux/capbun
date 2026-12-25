// Source: bun-v1.5.0 src/aot/lower/layouts/namespace_literals.rs | Eco: decouple

pub const Atom = u32; pub const ExprId = u32; pub const StmtId = u32; pub const SymbolId = u32;

pub struct PropertyPlace {
    root: SymbolId,
    names: std.array_list.Managed(Atom),
    static fn init(allocator: std.mem.Allocator, root: SymbolId): PropertyPlace {
        return PropertyPlace{ root: root, names: std.array_list.Managed(Atom).init(allocator) };
    }
    ~init() { _.names.deinit(); }
    fn eql(other: *const PropertyPlace): bool {
        return _.root == other.root && std.mem.eql(Atom, _.names.items, other.names.items);
    }
    fn hash(): u64 {
        let hasher = std.hash.Wyhash.init(0);
        std.hash.autoHash(&hasher, _.root);
        for (name of _.names.items) std.hash.autoHash(&hasher, name);
        return hasher.final();
    }
}

pub struct StoredLiteral { place: PropertyPlace, is_guarded: bool, ~init() { _.place.~init(); } }

pub fn find_first_namespace_literal(allocator: std.mem.Allocator, file: auto, literal: ExprId, known_undefined: Atom, place_mod: auto): ExprId! {
    if (!file.hir.is_js() || !is_empty_literal(file, literal)) return literal;
    const maybe_stored = find_stored_literal(allocator, file, literal, known_undefined, place_mod)?;
    if (maybe_stored == null || !maybe_stored.?.is_guarded) return literal;
    if (file.layouts.first_namespace_literals == null) {
        file.layouts.first_namespace_literals = compute_first_namespace_literals(allocator, file, known_undefined, place_mod)?;
    }
    if (first_map := file.layouts.first_namespace_literals) {
        if (first := first_map.get(literal)) return first;
    }
    return literal;
}

fn is_empty_literal(file: auto, literal: ExprId): bool {
    switch (file.hir.exprAt(literal).kind) {
        .Object properties => return properties.is_empty(),
        else => return false,
    }
}

fn compute_first_namespace_literals(allocator: std.mem.Allocator, file: auto, known_undefined: Atom, place_mod: auto): std.AutoHashMap(ExprId, ExprId)! {
    let first_at_place = std.AutoHashMap(u64, ExprId).init(allocator);
    defer first_at_place.deinit();
    let first_literals = std.AutoHashMap(ExprId, ExprId).init(allocator);
    errdefer first_literals.deinit();
    const total: u32 = @intCast(file.hir.exprs.len);
    let literal: ExprId = 0;
    while (literal < total) : (literal += 1) {
        if (!is_empty_literal(file, literal)) continue;
        if (stored := find_stored_literal(allocator, file, literal, known_undefined, place_mod)?) {
            const key = stored.place.hash();
            const first = first_at_place.get(key) ?? literal;
            if (!first_at_place.contains(key)) first_at_place.put(key, literal)?;
            if (stored.is_guarded && first != literal) first_literals.put(literal, first)?;
        }
    }
    return first_literals;
}

fn find_stored_literal(allocator: std.mem.Allocator, file: auto, literal: ExprId, known_undefined: Atom, place_mod: auto): (StoredLiteral?)! {
    const hir = file.hir;
    const bound = file.bound;
    let value = bound.outermost_type_assertion(hir, literal);
    let asked = std.array_list.Managed(ExprId).init(allocator);
    defer asked.deinit();

    switch (bound.parent_of_expr(value)) {
        .Expr parent => {
            if (parent_id := parent.some()) {
                switch (hir.exprAt(parent_id).kind) {
                    .Binary bin => { if ((bin.op == .Or || bin.op == .Nullish) && bin.right == value) { asked.append(bin.left)?; value = bound.outermost_type_assertion(hir, parent_id); } }
                    else => {}
                }
            }
        }
        else => {}
    }

    let is_guarded = false;
    let place = PropertyPlace.init(allocator, 0);
    let statement: StmtId? = null;
    switch (bound.parent_of_expr(value)) {
        .VarInit declaration => {
            const pattern = hir.varDeclAt(declaration).pat;
            switch (hir.patAt(pattern).kind) {
                .Ident => {}
                else => { return null; }
            }
            const root_opt = bound.declared_var_symbol(pattern).some();
            if (root_opt == null) return null;
            place.root = root_opt.?;
            statement = bound.var_stmt[declaration.idx()].some();
        }
        .Expr assign => {
            const assign_id = assign.some() ?? return null;
            switch (hir.exprAt(assign_id).kind) {
                .Assign a => {
                    let op_ok = true;
                    if (op := a.op) op_ok = (op == .Or || op == .Nullish);
                    if (!op_ok || a.value != value) return null;
                    is_guarded = a.op != null;
                    if (found_place := place_mod.find_property_place(allocator, hir, bound, a.target)?) {
                        place = move found_place;
                    } else return null;
                    switch (bound.parent_of_expr(assign_id)) {
                        .Stmt stmt => statement = stmt.some(),
                        .Expr around => {
                            if (around_id := around.some()) {
                                switch (hir.exprAt(around_id).kind) {
                                    .Binary bin => {
                                        if ((bin.op == .Or || bin.op == .Nullish) && bin.right == assign_id) asked.append(bin.left)?;
                                    }
                                    else => {}
                                }
                            }
                        }
                        else => {}
                    }
                }
                else => { return null; }
            }
        }
        else => { return null; }
    }

    if (stmt := statement) {
        if (test_expr := find_test_around(hir, bound, stmt)) {
            if (tests_absence(allocator, hir, bound, test_expr, &place, known_undefined, place_mod)?) is_guarded = true;
        }
    }
    if (!is_guarded) {
        for (asked_expr of asked.items) { if (is_place_match(allocator, hir, bound, asked_expr, &place, place_mod)?) { is_guarded = true; break; } }
    }
    return StoredLiteral{ place: move place, is_guarded: is_guarded };
}

fn find_test_around(hir: auto, bound: auto, statement: StmtId): ExprId? {
    let branch = statement;
    while (true) {
        switch (bound.parent_of_stmt(branch)) {
            .Stmt around => {
                const around_id = around.some() ?? return null;
                switch (hir.stmtAt(around_id).kind) {
                    .If if_stmt => return if (if_stmt.yes == branch) if_stmt.test_expr else null,
                    .Block => branch = around_id,
                    else => return null,
                }
            }
            else => return null,
        }
    }
}

fn is_place_match(allocator: std.mem.Allocator, hir: auto, bound: auto, operand: ExprId, place: *const PropertyPlace, place_mod: auto): bool! {
    if (found := place_mod.find_property_place(allocator, hir, bound, operand)?) return found.eql(place);
    return false;
}

fn is_nothing(hir: auto, bound: auto, operand: ExprId, known_undefined: Atom): bool {
    switch (hir.exprAt(operand).kind) {
        .Null => return true,
        .Unary u => return u.op == .Void,
        .Ident name => return name == known_undefined && bound.binding(operand) == .Free,
        else => return false,
    }
}

fn tests_absence(allocator: std.mem.Allocator, hir: auto, bound: auto, test_expr: ExprId, place: *const PropertyPlace, known_undefined: Atom, place_mod: auto): bool! {
    switch (hir.exprAt(test_expr).kind) {
        .Unary u => return if (u.op == .Not) is_place_match(allocator, hir, bound, u.operand, place, place_mod)? else false,
        .Binary bin => {
            if (bin.op != .EqEq && bin.op != .EqEqEq) return false;
            const pairs: [2][2]ExprId = [[bin.left, bin.right], [bin.right, bin.left]];
            for (pair of pairs) {
                const asked = pair[0];
                const other = pair[1];
                switch (hir.exprAt(asked).kind) {
                    .Unary u => {
                        if (u.op == .Typeof) {
                            const names_undef = switch (hir.exprAt(other).kind) { .String text => text == known_undefined, else => false };
                            if (names_undef && is_place_match(allocator, hir, bound, u.operand, place, place_mod)?) return true;
                        } else if (is_nothing(hir, bound, other, known_undefined) && is_place_match(allocator, hir, bound, asked, place, place_mod)?) return true;
                    }
                    else => { if (is_nothing(hir, bound, other, known_undefined) && is_place_match(allocator, hir, bound, asked, place, place_mod)?) return true; }
                }
            }
            return false;
        }
        else => return false,
    }
}
