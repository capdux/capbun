// Source: bun-v1.5.0 src/aot/lower/module/left_out.rs | Eco: decouple

import load_proj from "../../load/project.cp";

pub const FileId = load_proj.FileId;
pub const ClassId = u32;
pub const MemberId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;
pub const VarDeclId = u32;

pub union(enum) Declaration {
    Declarator: VarDeclId,
    Class: ClassId,
    Statement: StmtId,
    HeritageCheck: ClassId,
    KeyConversion: MemberId,
    ObjectNeverHandedOn: SymbolId,
}

pub struct LeftOutEntry { file: FileId, declaration: Declaration }
pub struct LeftOutDeclarator { file: FileId, declarator: VarDeclId }

pub struct LeftOutDeclarations {
    entries: std.AutoHashMap(LeftOutEntry, void),

    static fn init(allocator: std.mem.Allocator): LeftOutDeclarations {
        return LeftOutDeclarations{ entries: std.AutoHashMap(LeftOutEntry, void).init(allocator) };
    }

    ~init() { _.entries.deinit(); }

    fn fingerprint(hash_of_file: auto): u64 {
        let acc: u64 = 0;
        let it = _.entries.keyIterator();
        while (entry := it.next()) {
            const file_hash = hash_of_file(entry.file);
            let hasher = std.hash.Wyhash.init(file_hash);
            std.hash.autoHash(&hasher, entry.declaration);
            acc +%= hasher.final();
        }
        return acc;
    }

    fn leave_out_declarator(*_, file: FileId, declarator: VarDeclId)! {
        _.entries.put(LeftOutEntry{ file: file, declaration: Declaration{ Declarator: declarator } }, undefined)?;
    }

    fn leave_out_class(*_, file: FileId, class_id: ClassId)! {
        _.entries.put(LeftOutEntry{ file: file, declaration: Declaration{ Class: class_id } }, undefined)?;
    }

    fn keep_heritage_check(*_, file: FileId, class_id: ClassId)! {
        _.entries.put(LeftOutEntry{ file: file, declaration: Declaration{ HeritageCheck: class_id } }, undefined)?;
    }

    fn keep_key_conversion(*_, file: FileId, member: MemberId)! {
        _.entries.put(LeftOutEntry{ file: file, declaration: Declaration{ KeyConversion: member } }, undefined)?;
    }

    fn leave_out_statement(*_, file: FileId, hir: auto, statement: StmtId)! {
        switch (hir.stmtAt(statement).kind) {
            .Var declarators => {
                for (declarator of declarators.iter()) {
                    _.leave_out_declarator(file, declarator)?;
                }
            }
            .Class class_id => _.leave_out_class(file, class_id)?,
            else => _.entries.put(LeftOutEntry{ file: file, declaration: Declaration{ Statement: statement } }, undefined)?,
        }
    }

    fn note_object_never_handed_on(*_, file: FileId, variable: SymbolId)! {
        _.entries.put(LeftOutEntry{ file: file, declaration: Declaration{ ObjectNeverHandedOn: variable } }, undefined)?;
    }

    fn is_object_never_handed_on(file: FileId, variable: SymbolId): bool {
        return _.entries.contains(LeftOutEntry{ file: file, declaration: Declaration{ ObjectNeverHandedOn: variable } });
    }

    fn declarators_left_out(allocator: std.mem.Allocator): std.array_list.Managed(LeftOutDeclarator)! {
        let out = std.array_list.Managed(LeftOutDeclarator).init(allocator);
        errdefer out.deinit();
        let it = _.entries.keyIterator();
        while (entry := it.next()) {
            switch (entry.declaration) {
                .Declarator d => out.append(LeftOutDeclarator{ file: entry.file, declarator: d })?,
                else => {}
            }
        }
        return out;
    }

    fn is_declarator_left_out(file: FileId, declarator: VarDeclId): bool {
        return _.entries.contains(LeftOutEntry{ file: file, declaration: Declaration{ Declarator: declarator } });
    }

    fn is_class_left_out(file: FileId, class_id: ClassId): bool {
        return _.entries.contains(LeftOutEntry{ file: file, declaration: Declaration{ Class: class_id } });
    }

    fn is_heritage_check_kept(file: FileId, class_id: ClassId): bool {
        return _.entries.contains(LeftOutEntry{ file: file, declaration: Declaration{ HeritageCheck: class_id } });
    }

    fn is_key_conversion_kept(file: FileId, member: MemberId): bool {
        return _.entries.contains(LeftOutEntry{ file: file, declaration: Declaration{ KeyConversion: member } });
    }

    fn is_statement_left_out(file: FileId, statement: StmtId): bool {
        return _.entries.contains(LeftOutEntry{ file: file, declaration: Declaration{ Statement: statement } });
    }
}
