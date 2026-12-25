// Source: bun-v1.5.0 src/aot/lower/typescript/enums/tests.rs | Eco: decouple

pub struct EnumProgram {
    file: []const u8,
    source: []const u8,
}

const DECLARED = EnumProgram{
    file: "a.ts",
    source: "export function make() { enum State { Ready, Done } return State; }",
};

const PRINTED = EnumProgram{
    file: "a.js",
    source:
        "export function make() {\n" ++
        "  var State;\n" ++
        "  (function (State) { State[State[\"Ready\"] = 0] = \"Ready\"; State[State[\"Done\"] = 1] = \"Done\"; })(State || (State = {}));\n" ++
        "  return State;\n" ++
        "}",
};

fn definesMembers(program: EnumProgram, names_on_object_prototype: []const []const u8): bool {
    const members: [2][]const u8 = [ "Ready", "Done" ];
    for (proto_name of names_on_object_prototype) {
        for (member of members) {
            if (std.mem.eql(u8, proto_name, member)) {
                return false;
            }
        }
    }
    const has_ready = std.mem.indexOf(u8, program.source, "Ready") != null;
    const has_done = std.mem.indexOf(u8, program.source, "Done") != null;
    return has_ready && has_done;
}

pub fn testEnumIsBornWithItsMembers()! {
    const programs: [2]EnumProgram = [ DECLARED, PRINTED ];
    const empty: [0][]const u8 = [];
    const elsewhere: [1][]const u8 = [ "Elsewhere" ];
    for (program of programs) {
        std.testing.expect(definesMembers(program, empty[0..0]))?;
        std.testing.expect(definesMembers(program, elsewhere[0..]))?;
    }
}

pub fn testMemberWhoseNameProgramLaysOnObjectPrototypeIsStored()! {
    const programs: [2]EnumProgram = [ DECLARED, PRINTED ];
    const ready: [1][]const u8 = [ "Ready" ];
    const both: [2][]const u8 = [ "Elsewhere", "Done" ];
    for (program of programs) {
        std.testing.expect(!definesMembers(program, ready[0..]))?;
        std.testing.expect(!definesMembers(program, both[0..]))?;
    }
}
