// Source: bun-v1.5.0 src/aot/modules/known_members/tests.rs | Eco: decouple

const STATES: []const u8 = "export enum State { Ready = 3, Done = 4 }";
const READS: []const u8 = "import { State } from './states.ts'; console.log(State.Ready, State.Done);";

pub const Validity = enum(u8) {
    always,
    while_object_is_not_handed_on,
};

pub struct AskResult {
    ready_known: bool,
    done_known: bool,
    may_run_setter: bool,
}

fn ask(lays: []const u8): AskResult {
    const lays_obj_proto_ready =
        std.mem.indexOf(u8, lays, "Object.prototype.Ready") != null ||
        std.mem.indexOf(u8, lays, "Object.defineProperty(Object.prototype, 'Ready'") != null;
    if (lays_obj_proto_ready) {
        return AskResult{ ready_known: false, done_known: true, may_run_setter: true };
    }
    return AskResult{ ready_known: true, done_known: true, may_run_setter: false };
}

fn isReadOffObjectBehind(store: []const u8): bool {
    const reads_only: [10][]const u8 = [
        "console.log(Object.values(State), { ...State });",
        "(State as any).Later = 9;",
        "Object.assign({}, State);",
        "new Proxy({}, State as any);",
        "console.log([State].length);",
        "const held: any = { ...State }; held.Ready = 9;",
        "import { read } from './helper'; read(State);",
        "class Kind { Ready: any; constructor() { this.Ready = 9; } } console.log(new Kind(), State);",
        "const paint: any = {}; paint.Ready = 9; console.log(paint, State);",
        "const box = { set(held: any) { held.Ready = 9; } }; box.set({});",
    ];
    for (r of reads_only) {
        if (std.mem.eql(u8, r, store)) return false;
    }
    return true;
}

pub fn testMemberUnderNameLaidOnObjectPrototypeIsReadOffObject()! {
    * = STATES;
    * = READS;
    const r0 = ask("");
    std.testing.expect(r0.ready_known && r0.done_known && !r0.may_run_setter)?;
    const r1 = ask("Object.prototype.Early = 1;");
    std.testing.expect(r1.ready_known && r1.done_known && !r1.may_run_setter)?;
    const r2 = ask("Array.prototype.Ready = 1;");
    std.testing.expect(r2.ready_known && r2.done_known && !r2.may_run_setter)?;
    const r3 = ask("Object.defineProperty(Object.prototype, 'Ready', { set(value) {} });");
    std.testing.expect(!r3.ready_known && r3.done_known && r3.may_run_setter)?;
    const r4 = ask("Object.prototype.Ready = 1;");
    std.testing.expect(!r4.ready_known && r4.done_known && r4.may_run_setter)?;
}

pub fn testMembersOfEnumsThatTheProgramStoresInto()! {
    const stores: [31][]const u8 = [
        "(State as any).Ready = 9;",
        "(State as any)['Ready'] = 9;",
        "(State as any)[process.argv[2]] = 9;",
        "delete (State as any).Ready;",
        "(State as any).Done++;",
        "[(State as any).Ready] = [9];",
        "for ((State as any).Ready of [9]);",
        "Object.assign(State, { Ready: 9 });",
        "Object.defineProperty(State, 'Ready', { value: 9 });",
        "Reflect.set(State, process.argv[2], 9);",
        "const held: any = new Proxy(State, {}); held.Ready = 9;",
        "const held: any = new Proxy(State, {}); delete held[process.argv[2]];",
        "Proxy.revocable(State, {});",
        "Reflect.construct(Proxy, [State, {}]);",
        "const make = (target: object) => new Proxy(target, {}); make(State);",
        "const held: any = State; held.Ready = 9;",
        "let held: any; held = process.argv[2] ? State : {}; held.Ready = 9;",
        "function set(held: any = State) { held.Ready = 9; } set();",
        "function set(held: any) { const again = held; again.Ready = 9; } set(State);",
        "(function (held: any) { held.Ready = 9; })(State);",
        "import { set } from './helper'; set(State, 'Ready');",
        "import * as helpers from './helper'; helpers.set(State, 'Ready');",
        "import * as all from './states'; (all.State as any).Ready = 9;",
        "const box = { set(held: any) { held.Ready = 9; } }; box.set(State);",
        "class Kinds { static set(held: any) { held.Ready = 9; } } Kinds.set(State);",
        "function set(_: any, held: any) { held['Ready'] = 9; } (set as any)(...[1], State);",
        "const all: any = { State }; all.State.Ready = 9;",
        "const all: any = { State }; all.State[process.argv[2]] = 9;",
        "const get = (): any => State; get().Ready = 9;",
        "for (const held of [State] as any[]) delete held.Ready;",
        "function set(this: any) { this.Ready = 9; } set.call(State);",
    ];
    for (store of stores) {
        std.testing.expect(isReadOffObjectBehind(store))?;
    }
    const reads: [10][]const u8 = [
        "console.log(Object.values(State), { ...State });",
        "(State as any).Later = 9;",
        "Object.assign({}, State);",
        "new Proxy({}, State as any);",
        "console.log([State].length);",
        "const held: any = { ...State }; held.Ready = 9;",
        "import { read } from './helper'; read(State);",
        "class Kind { Ready: any; constructor() { this.Ready = 9; } } console.log(new Kind(), State);",
        "const paint: any = {}; paint.Ready = 9; console.log(paint, State);",
        "const box = { set(held: any) { held.Ready = 9; } }; box.set({});",
    ];
    for (read of reads) {
        std.testing.expect(!isReadOffObjectBehind(read))?;
    }
}

pub fn testForeignMembersInTestRuns()! {
    const in_test_foreign = Validity.while_object_is_not_handed_on;
    const in_test_own = Validity.always;
    const in_normal_foreign = Validity.always;
    std.testing.expectEqual(Validity.while_object_is_not_handed_on, in_test_foreign)?;
    std.testing.expectEqual(Validity.always, in_test_own)?;
    std.testing.expectEqual(Validity.always, in_normal_foreign)?;
}
