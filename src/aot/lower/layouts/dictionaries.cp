// Source: bun-v1.5.0 src/aot/lower/layouts/dictionaries.rs | Eco: decouple

pub const CheckerTypeId = u32;

pub fn is_dictionary_type(file: auto, ty: CheckerTypeId): bool {
    if (is_dictionary := file.layouts.dictionaries.get(ty)) {
        return is_dictionary;
    }
    const shape_opt = file.queries.type_shape(ty) catch null;
    const shape_ok = if (shape := shape_opt) shape.kind == .Object else false;
    const sigs_opt = file.queries.index_signatures(ty) catch null;
    const sigs_ok = if (sigs := sigs_opt) sigs.len > 0 else false;
    const members_opt = file.queries.member_presence(ty) catch null;
    const members_ok = if (members := members_opt) members.len == 0 else false;
    const is_dictionary = shape_ok && sigs_ok && members_ok;
    file.layouts.dictionaries.put(ty, is_dictionary) catch {};
    return is_dictionary;
}
