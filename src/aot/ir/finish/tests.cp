// Source: bun-v1.5.0 src/aot/ir/finish/tests.rs | Eco: decouple

pub const DROPPED_VALUE_COUNT: usize = 3;
pub const LONG_LIST_LENGTH: u32 = 300;
pub const ABSENT_WORD: u32 = 0xFFFF_FFFF;
pub const STANDS_IN_TAIL_POSITION: u32 = 0x8000_0000;
pub const MAX_SPARE_BLOCKS: usize = 64;
pub const MAX_SPARE_VALUES: usize = 256;

pub enum TypeId: u32 {
    Anything = 0,
    Boolean = 1,
    Number = 2,
    String = 3,
}

pub enum Opcode: u16 {
    Undefined = 1,
    Null = 2,
    Integer = 3,
    Call = 4,
    Strcat = 5,
    NewObject = 6,
    NewTemplateObject = 7,
    CatchValue = 8,
    TypeTest = 9,

    fn toWire(): u32 {
        return @intFromEnum(_) as u32;
    }
}

pub enum TerminatorKind: u8 {
    Return = 0,
    Jump = 1,
    Branch = 2,
    Switch = 3,
    Throw = 4,
    Unreachable = 5,
}

pub enum BlockRole: u8 {
    Ordinary = 0,
    CatchHandler = 1,
    CleanupHandler = 2,
}

pub enum HandlerRoleTag: u8 {
    Catch = 0,
    IterationCleanup = 1,
    DisposalCleanup = 2,
}

pub struct HandlerRole {
    tag: HandlerRoleTag,
    subject: ValueId?,

    static fn catchRole(): HandlerRole {
        return HandlerRole{ tag: .Catch, subject: null };
    }

    static fn iterationCleanup(subject: ValueId): HandlerRole {
        return HandlerRole{ tag: .IterationCleanup, subject: subject };
    }

    static fn disposalCleanup(subject: ValueId): HandlerRole {
        return HandlerRole{ tag: .DisposalCleanup, subject: subject };
    }
}

pub struct ValueId {
    index: u32,

    static fn new(index: usize): ValueId {
        return ValueId{ index: index as u32 };
    }

    fn idx(): usize {
        return _.index as usize;
    }

    fn eql(other: ValueId): bool {
        return _.index == other.index;
    }
}

pub struct BlockId {
    index: u32,

    static fn new(index: usize): BlockId {
        return BlockId{ index: index as u32 };
    }

    fn idx(): usize {
        return _.index as usize;
    }

    fn eql(other: BlockId): bool {
        return _.index == other.index;
    }
}

pub struct TemplateString {
    cooked: u32?,
    raw: u32,
}

pub struct EdgeTarget {
    block: BlockId,
    arguments: std.array_list.Managed(ValueId),
    proofs: std.array_list.Managed(u32),

    static fn init(allocator: std.mem.Allocator, block: BlockId): EdgeTarget {
        return EdgeTarget{
            block: block,
            arguments: std.array_list.Managed(ValueId).init(allocator),
            proofs: std.array_list.Managed(u32).init(allocator),
        };
    }

    ~init() {
        _.arguments.deinit();
        _.proofs.deinit();
    }
}

pub struct FinishedValue {
    id: ValueId,
    opcode: Opcode,
    position: u32?,
    tail_position: bool,
    fields: std.array_list.Managed(u32),

    ~init() {
        _.fields.deinit();
    }
}

pub struct FinishedTerminator {
    kind: TerminatorKind,
    position: u32?,
    fields: std.array_list.Managed(u32),
    targets: std.array_list.Managed(EdgeTarget),

    static fn init(allocator: std.mem.Allocator, kind: TerminatorKind, position: u32?): FinishedTerminator {
        return FinishedTerminator{
            kind: kind,
            position: position,
            fields: std.array_list.Managed(u32).init(allocator),
            targets: std.array_list.Managed(EdgeTarget).init(allocator),
        };
    }

    ~init() {
        _.fields.deinit();
        for (*t of _.targets.items) t.~init();
        _.targets.deinit();
    }
}

pub struct FinishedBlock {
    id: BlockId,
    role: BlockRole,
    handler_block: BlockId?,
    subject: ValueId?,
    first_parameter: ValueId,
    parameter_types: std.array_list.Managed(TypeId?),
    values: std.array_list.Managed(FinishedValue),
    terminator: FinishedTerminator,

    static fn init(allocator: std.mem.Allocator, id: BlockId, role: BlockRole): FinishedBlock {
        return FinishedBlock{
            id: id,
            role: role,
            handler_block: null,
            subject: null,
            first_parameter: ValueId.new(0),
            parameter_types: std.array_list.Managed(TypeId?).init(allocator),
            values: std.array_list.Managed(FinishedValue).init(allocator),
            terminator: FinishedTerminator.init(allocator, .Unreachable, null),
        };
    }

    ~init() {
        _.parameter_types.deinit();
        for (*v of _.values.items) v.~init();
        _.values.deinit();
        _.terminator.~init();
    }

    fn firstValue(): ValueId {
        return ValueId{ index: _.first_parameter.index + (_.parameter_types.items.len as u32) };
    }
}

pub struct FinishedBody {
    block_count: u32,
    value_count: u32,
    blocks: std.array_list.Managed(FinishedBlock),
    code: std.array_list.Managed(u32),

    static fn init(allocator: std.mem.Allocator): FinishedBody {
        return FinishedBody{
            block_count: 0,
            value_count: 0,
            blocks: std.array_list.Managed(FinishedBlock).init(allocator),
            code: std.array_list.Managed(u32).init(allocator),
        };
    }

    ~init() {
        for (*b of _.blocks.items) b.~init();
        _.blocks.deinit();
        _.code.deinit();
    }

    fn checkStream(): bool {
        return _.block_count as usize == _.blocks.items.len && _.code.items.len == _.code.capacity;
    }

    fn eql(other: FinishedBody): bool {
        if (_.block_count != other.block_count || _.value_count != other.value_count) return false;
        if (_.blocks.items.len != other.blocks.items.len) return false;
        return std.mem.eql(u32, _.code.items, other.code.items);
    }
}

pub struct FinishScratch {
    is_reached: std.array_list.Managed(bool),
    block_numbers: std.array_list.Managed(u32),
    numbers: std.array_list.Managed(u32),
    order: std.array_list.Managed(u32),
    stack: std.array_list.Managed(u32),

    static fn init(allocator: std.mem.Allocator): FinishScratch {
        return FinishScratch{
            is_reached: std.array_list.Managed(bool).init(allocator),
            block_numbers: std.array_list.Managed(u32).init(allocator),
            numbers: std.array_list.Managed(u32).init(allocator),
            order: std.array_list.Managed(u32).init(allocator),
            stack: std.array_list.Managed(u32).init(allocator),
        };
    }

    ~init() {
        _.is_reached.deinit();
        _.block_numbers.deinit();
        _.numbers.deinit();
        _.order.deinit();
        _.stack.deinit();
    }

    fn recycle(*_) {
        if (_.is_reached.capacity > MAX_SPARE_BLOCKS) {
            _.is_reached.clearAndFree();
        } else {
            _.is_reached.clearRetainingCapacity();
        }
        if (_.block_numbers.capacity > MAX_SPARE_BLOCKS) {
            _.block_numbers.clearAndFree();
        } else {
            _.block_numbers.clearRetainingCapacity();
        }
        if (_.numbers.capacity > MAX_SPARE_VALUES) {
            _.numbers.clearAndFree();
        } else {
            _.numbers.clearRetainingCapacity();
        }
        if (_.order.capacity > MAX_SPARE_BLOCKS) {
            _.order.clearAndFree();
        } else {
            _.order.clearRetainingCapacity();
        }
        if (_.stack.capacity > MAX_SPARE_BLOCKS) {
            _.stack.clearAndFree();
        } else {
            _.stack.clearRetainingCapacity();
        }
    }
}

pub struct PendingEdge {
    target: BlockId,
    arguments: std.array_list.Managed(ValueId),
    proofs: std.array_list.Managed(u32),

    ~init() {
        _.arguments.deinit();
        _.proofs.deinit();
    }
}

pub struct PendingValue {
    id: ValueId,
    block: BlockId,
    opcode: Opcode,
    position: u32?,
    tail_position: bool,
    is_ssa_undefined: bool,
    fields: std.array_list.Managed(u32),
    value_operand_slots: std.array_list.Managed(usize),

    ~init() {
        _.fields.deinit();
        _.value_operand_slots.deinit();
    }
}

pub struct PendingBlock {
    id: BlockId,
    role: BlockRole,
    handler: BlockId?,
    subject: ValueId?,
    sealed: bool,
    is_loop_header: bool,
    explicit_params: std.array_list.Managed(ValueId),
    explicit_param_types: std.array_list.Managed(TypeId?),
    edge_results: std.array_list.Managed(ValueId),
    terminator_kind: TerminatorKind,
    terminator_position: u32?,
    terminator_fields: std.array_list.Managed(u32),
    terminator_value_slots: std.array_list.Managed(usize),
    edges: std.array_list.Managed(PendingEdge),

    static fn init(allocator: std.mem.Allocator, id: BlockId, role: BlockRole): PendingBlock {
        return PendingBlock{
            id: id,
            role: role,
            handler: null,
            subject: null,
            sealed: false,
            is_loop_header: false,
            explicit_params: std.array_list.Managed(ValueId).init(allocator),
            explicit_param_types: std.array_list.Managed(TypeId?).init(allocator),
            edge_results: std.array_list.Managed(ValueId).init(allocator),
            terminator_kind: .Unreachable,
            terminator_position: null,
            terminator_fields: std.array_list.Managed(u32).init(allocator),
            terminator_value_slots: std.array_list.Managed(usize).init(allocator),
            edges: std.array_list.Managed(PendingEdge).init(allocator),
        };
    }

    ~init() {
        _.explicit_params.deinit();
        _.explicit_param_types.deinit();
        _.edge_results.deinit();
        _.terminator_fields.deinit();
        _.terminator_value_slots.deinit();
        for (*e of _.edges.items) e.~init();
        _.edges.deinit();
    }
}

pub struct VariableSlot {
    ty: TypeId?,
    current_value: ValueId?,
    written_count: u32,
}

pub struct FunctionBuilder {
    allocator: std.mem.Allocator,
    param_count: u32,
    next_value_id: u32,
    current_block: BlockId,
    current_position: u32?,
    in_tail_position: bool,
    blocks: std.array_list.Managed(PendingBlock),
    values: std.array_list.Managed(PendingValue),
    variables: std.array_list.Managed(VariableSlot),

    static fn init(allocator: std.mem.Allocator, param_count: usize): FunctionBuilder! {
        let b = FunctionBuilder{
            allocator: allocator,
            param_count: param_count as u32,
            next_value_id: param_count as u32,
            current_block: BlockId.new(0),
            current_position: null,
            in_tail_position: false,
            blocks: std.array_list.Managed(PendingBlock).init(allocator),
            values: std.array_list.Managed(PendingValue).init(allocator),
            variables: std.array_list.Managed(VariableSlot).init(allocator),
        };
        errdefer b.~init();
        let entry = PendingBlock.init(allocator, BlockId.new(0), .Ordinary);
        entry.sealed = true;
        b.blocks.append(entry)?;
        return b;
    }

    ~init() {
        for (*blk of _.blocks.items) blk.~init();
        _.blocks.deinit();
        for (*v of _.values.items) v.~init();
        _.values.deinit();
        _.variables.deinit();
    }

    fn parameter(index: usize): ValueId {
        return ValueId.new(index);
    }

    fn createBlock(*_, handler: BlockId?): BlockId! {
        const id = BlockId.new(_.blocks.items.len);
        let blk = PendingBlock.init(_.allocator, id, .Ordinary);
        blk.handler = handler;
        _.blocks.append(blk)?;
        return id;
    }

    fn createHandler(*_, role: HandlerRole, outer_handler: BlockId?): BlockId! {
        const id = BlockId.new(_.blocks.items.len);
        const brole: BlockRole = if (role.tag == .Catch) .CatchHandler else .CleanupHandler;
        let blk = PendingBlock.init(_.allocator, id, brole);
        blk.handler = outer_handler;
        blk.subject = role.subject;
        _.blocks.append(blk)?;
        return id;
    }

    fn seal(*_, block: BlockId) {
        _.blocks.items[block.idx()].sealed = true;
    }

    fn switchTo(*_, block: BlockId) {
        _.current_block = block;
    }

    fn setPosition(*_, pos: u32?) {
        _.current_position = pos;
    }

    fn setTailPosition(*_, enabled: bool): bool {
        const prev = _.in_tail_position;
        _.in_tail_position = enabled;
        return prev;
    }

    fn allocValueId(*_): ValueId {
        const id = ValueId{ index: _.next_value_id };
        _.next_value_id += 1;
        return id;
    }

    fn addParameter(*_, block: BlockId, ty: TypeId?): ValueId! {
        const vid = _.allocValueId();
        _.blocks.items[block.idx()].explicit_params.append(vid)?;
        _.blocks.items[block.idx()].explicit_param_types.append(ty)?;
        return vid;
    }

    fn addEdgeResult(*_, block: BlockId): ValueId! {
        const vid = _.allocValueId();
        _.blocks.items[block.idx()].edge_results.append(vid)?;
        return vid;
    }

    fn createVariable(*_, ty: TypeId?): usize! {
        const idx = _.variables.items.len;
        _.variables.append(VariableSlot{ ty: ty, current_value: null, written_count: 0 })?;
        return idx;
    }

    fn writeVariable(*_, variable: usize, val: ValueId) {
        _.variables.items[variable].current_value = val;
        _.variables.items[variable].written_count += 1;
    }

    fn readVariable(*_, variable: usize): ValueId! {
        if (val := _.variables.items[variable].current_value) {
            return val;
        }
        const vid = _.emitSimple(.Undefined, null, true)?;
        _.variables.items[variable].current_value = vid;
        return vid;
    }

    fn emitSimple(*_, opcode: Opcode, pos: u32?, is_ssa_undef: bool): ValueId! {
        const vid = _.allocValueId();
        _.values.append(PendingValue{
            id: vid,
            block: _.current_block,
            opcode: opcode,
            position: pos,
            tail_position: _.in_tail_position,
            is_ssa_undefined: is_ssa_undef,
            fields: std.array_list.Managed(u32).init(_.allocator),
            value_operand_slots: std.array_list.Managed(usize).init(_.allocator),
        })?;
        return vid;
    }

    fn undefinedVal(*_): ValueId! {
        return _.emitSimple(.Undefined, _.current_position, false);
    }

    fn nullVal(*_): ValueId! {
        return _.emitSimple(.Null, _.current_position, false);
    }

    fn catchValue(*_): ValueId! {
        return _.emitSimple(.CatchValue, _.current_position, false);
    }

    fn integer(*_, value_i64: i64): ValueId! {
        const vid = _.allocValueId();
        let fields = std.array_list.Managed(u32).init(_.allocator);
        errdefer fields.deinit();
        const bits: u64 = @bitCast(value_i64);
        const lo: u32 = @truncate(bits & 0xFFFF_FFFF);
        const hi: u32 = @truncate(bits >> 32);
        fields.append(lo)?;
        fields.append(hi)?;
        _.values.append(PendingValue{
            id: vid,
            block: _.current_block,
            opcode: .Integer,
            position: _.current_position,
            tail_position: _.in_tail_position,
            is_ssa_undefined: false,
            fields: fields,
            value_operand_slots: std.array_list.Managed(usize).init(_.allocator),
        })?;
        return vid;
    }

    fn strcat(*_, parts: []const ValueId): ValueId! {
        const vid = _.allocValueId();
        let fields = std.array_list.Managed(u32).init(_.allocator);
        errdefer fields.deinit();
        let slots = std.array_list.Managed(usize).init(_.allocator);
        errdefer slots.deinit();
        fields.append(parts.len as u32)?;
        for (p of parts) {
            slots.append(fields.items.len)?;
            fields.append(p.index)?;
        }
        _.values.append(PendingValue{
            id: vid,
            block: _.current_block,
            opcode: .Strcat,
            position: _.current_position,
            tail_position: _.in_tail_position,
            is_ssa_undefined: false,
            fields: fields,
            value_operand_slots: slots,
        })?;
        return vid;
    }

    fn callOp(
        *_,
        callee: ValueId,
        receiver: ValueId?,
        args: []const ValueId,
        key: u32?,
        name: u32?,
        expected_result: u32?,
        flags: u32,
    ): ValueId! {
        const vid = _.allocValueId();
        let fields = std.array_list.Managed(u32).init(_.allocator);
        errdefer fields.deinit();
        let slots = std.array_list.Managed(usize).init(_.allocator);
        errdefer slots.deinit();

        fields.append(flags)?;
        slots.append(fields.items.len)?;
        fields.append(callee.index)?;
        if (recv := receiver) {
            slots.append(fields.items.len)?;
            fields.append(recv.index)?;
        } else {
            fields.append(ABSENT_WORD)?;
        }
        fields.append(args.len as u32)?;
        for (a of args) {
            slots.append(fields.items.len)?;
            fields.append(a.index)?;
        }
        fields.append(if (k := key) k else ABSENT_WORD)?;
        fields.append(if (n := name) n else ABSENT_WORD)?;
        fields.append(if (er := expected_result) er else ABSENT_WORD)?;
        fields.append(ABSENT_WORD)?;
        fields.append(ABSENT_WORD)?;

        _.values.append(PendingValue{
            id: vid,
            block: _.current_block,
            opcode: .Call,
            position: _.current_position,
            tail_position: _.in_tail_position,
            is_ssa_undefined: false,
            fields: fields,
            value_operand_slots: slots,
        })?;
        return vid;
    }

    fn newObject(*_, layout: u32, extra: []const u32, proto: ValueId?, prop_vals: []const ValueId): ValueId! {
        const vid = _.allocValueId();
        let fields = std.array_list.Managed(u32).init(_.allocator);
        errdefer fields.deinit();
        let slots = std.array_list.Managed(usize).init(_.allocator);
        errdefer slots.deinit();
        fields.append(layout)?;
        fields.append(extra.len as u32)?;
        for (ex of extra) fields.append(ex)?;
        if (pr := proto) {
            slots.append(fields.items.len)?;
            fields.append(pr.index)?;
        } else {
            fields.append(ABSENT_WORD)?;
        }
        fields.append(prop_vals.len as u32)?;
        for (pv of prop_vals) {
            slots.append(fields.items.len)?;
            fields.append(pv.index)?;
        }
        _.values.append(PendingValue{
            id: vid,
            block: _.current_block,
            opcode: .NewObject,
            position: _.current_position,
            tail_position: _.in_tail_position,
            is_ssa_undefined: false,
            fields: fields,
            value_operand_slots: slots,
        })?;
        return vid;
    }

    fn newTemplateObject(*_, entries: []const TemplateString): ValueId! {
        const vid = _.allocValueId();
        let fields = std.array_list.Managed(u32).init(_.allocator);
        errdefer fields.deinit();
        fields.append(entries.len as u32)?;
        for (e of entries) {
            fields.append(if (c := e.cooked) c else ABSENT_WORD)?;
            fields.append(e.raw)?;
        }
        _.values.append(PendingValue{
            id: vid,
            block: _.current_block,
            opcode: .NewTemplateObject,
            position: _.current_position,
            tail_position: _.in_tail_position,
            is_ssa_undefined: false,
            fields: fields,
            value_operand_slots: std.array_list.Managed(usize).init(_.allocator),
        })?;
        return vid;
    }

    fn returnValue(*_, val: ValueId?)! {
        let blk = &_.blocks.items[_.current_block.idx()];
        blk.terminator_kind = .Return;
        blk.terminator_position = _.current_position;
        if (v := val) {
            blk.terminator_value_slots.append(blk.terminator_fields.items.len)?;
            blk.terminator_fields.append(v.index)?;
        }
    }

    fn throwValue(*_, val: ValueId)! {
        let blk = &_.blocks.items[_.current_block.idx()];
        blk.terminator_kind = .Throw;
        blk.terminator_position = _.current_position;
        blk.terminator_value_slots.append(blk.terminator_fields.items.len)?;
        blk.terminator_fields.append(val.index)?;
    }

    fn jump(*_, target: BlockId, args: []const ValueId)! {
        let blk = &_.blocks.items[_.current_block.idx()];
        blk.terminator_kind = .Jump;
        blk.terminator_position = _.current_position;
        let edge = PendingEdge{
            target: target,
            arguments: std.array_list.Managed(ValueId).init(_.allocator),
            proofs: std.array_list.Managed(u32).init(_.allocator),
        };
        errdefer edge.~init();
        edge.arguments.appendSlice(args)?;
        blk.edges.append(edge)?;
    }

    fn branch(*_, cond: ValueId, taken: BlockId, not_taken: BlockId)! {
        let blk = &_.blocks.items[_.current_block.idx()];
        blk.terminator_kind = .Branch;
        blk.terminator_position = _.current_position;
        blk.terminator_value_slots.append(blk.terminator_fields.items.len)?;
        blk.terminator_fields.append(cond.index)?;
        blk.edges.append(PendingEdge{
            target: taken,
            arguments: std.array_list.Managed(ValueId).init(_.allocator),
            proofs: std.array_list.Managed(u32).init(_.allocator),
        })?;
        blk.edges.append(PendingEdge{
            target: not_taken,
            arguments: std.array_list.Managed(ValueId).init(_.allocator),
            proofs: std.array_list.Managed(u32).init(_.allocator),
        })?;
    }

    fn switchOp(*_, subject: ValueId, keys: []const i64, targets: []const BlockId, otherwise: BlockId)! {
        let blk = &_.blocks.items[_.current_block.idx()];
        blk.terminator_kind = .Switch;
        blk.terminator_position = _.current_position;
        blk.terminator_value_slots.append(blk.terminator_fields.items.len)?;
        blk.terminator_fields.append(subject.index)?;
        blk.terminator_fields.append(keys.len as u32)?;
        for (k of keys) {
            const bits: u64 = @bitCast(k);
            blk.terminator_fields.append(@truncate(bits & 0xFFFF_FFFF))?;
            blk.terminator_fields.append(@truncate(bits >> 32))?;
        }
        for (t of targets) {
            blk.edges.append(PendingEdge{
                target: t,
                arguments: std.array_list.Managed(ValueId).init(_.allocator),
                proofs: std.array_list.Managed(u32).init(_.allocator),
            })?;
        }
        blk.edges.append(PendingEdge{
            target: otherwise,
            arguments: std.array_list.Managed(ValueId).init(_.allocator),
            proofs: std.array_list.Managed(u32).init(_.allocator),
        })?;
    }

    fn finish(*_, scratch: *FinishScratch): FinishedBody! {
        let body = FinishedBody.init(_.allocator);
        errdefer body.~init();

        const bcount = _.blocks.items.len;
        scratch.is_reached.clearRetainingCapacity();
        scratch.is_reached.appendNTimes(false, bcount)?;
        scratch.block_numbers.clearRetainingCapacity();
        scratch.block_numbers.appendNTimes(ABSENT_WORD, bcount)?;
        scratch.numbers.clearRetainingCapacity();
        scratch.numbers.appendNTimes(ABSENT_WORD, _.next_value_id as usize)?;
        scratch.order.clearRetainingCapacity();
        scratch.stack.clearRetainingCapacity();

        // BFS/DFS reachability from block 0 in deterministic order
        scratch.stack.append(0)?;
        while (scratch.stack.items.len > 0) {
            const cur = scratch.stack.pop().?;
            if (scratch.is_reached.items[cur as usize]) continue;
            scratch.is_reached.items[cur as usize] = true;
            scratch.order.append(cur)?;
            const blk = _.blocks.items[cur as usize];
            if (h := blk.handler) {
                if (!scratch.is_reached.items[h.idx()]) {
                    scratch.stack.append(h.index)?;
                }
            }
            let e_idx = blk.edges.items.len;
            while (e_idx > 0) {
                e_idx -= 1;
                const tgt = blk.edges.items[e_idx].target;
                if (!scratch.is_reached.items[tgt.idx()]) {
                    scratch.stack.append(tgt.index)?;
                }
            }
        }

        // Assign contiguous block numbers
        let new_blk_idx: u32 = 0;
        for (old_b of scratch.order.items) {
            scratch.block_numbers.items[old_b as usize] = new_blk_idx;
            new_blk_idx += 1;
        }
        body.block_count = new_blk_idx;

        // Assign contiguous value numbers: function params first
        let next_v: u32 = 0;
        while (next_v < _.param_count) : (next_v += 1) {
            scratch.numbers.items[next_v as usize] = next_v;
        }

        for (old_b of scratch.order.items) {
            const pblk = _.blocks.items[old_b as usize];
            const nb_id = BlockId{ index: scratch.block_numbers.items[old_b as usize] };
            let fblk = FinishedBlock.init(_.allocator, nb_id, pblk.role);
            errdefer fblk.~init();
            fblk.first_parameter = ValueId{ index: next_v };

            for (ep of pblk.explicit_params.items) {
                scratch.numbers.items[ep.idx()] = next_v;
                next_v += 1;
            }
            fblk.parameter_types.appendSlice(pblk.explicit_param_types.items)?;
            for (er of pblk.edge_results.items) {
                scratch.numbers.items[er.idx()] = next_v;
                next_v += 1;
            }

            // Emit SSA undefineds first, then ordinary values in this block
            let pass: u8 = 0;
            while (pass < 2) : (pass += 1) {
                for (pv of _.values.items) {
                    if (pv.block.index != old_b) continue;
                    if ((pass == 0) != pv.is_ssa_undefined) continue;
                    const mapped_id = ValueId{ index: next_v };
                    scratch.numbers.items[pv.id.idx()] = next_v;
                    next_v += 1;

                    let fv = FinishedValue{
                        id: mapped_id,
                        opcode: pv.opcode,
                        position: pv.position,
                        tail_position: pv.tail_position,
                        fields: std.array_list.Managed(u32).init(_.allocator),
                    };
                    errdefer fv.~init();
                    fv.fields.appendSlice(pv.fields.items)?;
                    for (slot of pv.value_operand_slots.items) {
                        const old_val = fv.fields.items[slot];
                        const mapped = scratch.numbers.items[old_val as usize];
                        fv.fields.items[slot] = mapped;
                    }

                    // Write wire code words
                    const head = pv.opcode.toWire() | (if (pv.tail_position) STANDS_IN_TAIL_POSITION else 0);
                    body.code.append(head)?;
                    body.code.appendSlice(fv.fields.items)?;
                    fblk.values.append(fv)?;
                }
            }

            body.blocks.append(fblk)?;
        }

        body.value_count = next_v;

        // Second pass: resolve handlers, subjects, and terminators
        let oi: usize = 0;
        while (oi < scratch.order.items.len) : (oi += 1) {
            const old_b = scratch.order.items[oi];
            const pblk = _.blocks.items[old_b as usize];
            let fblk = &body.blocks.items[oi];
            if (h := pblk.handler) {
                const mh = scratch.block_numbers.items[h.idx()];
                if (mh != ABSENT_WORD) fblk.handler_block = BlockId{ index: mh };
            }
            if (subj := pblk.subject) {
                const ms = scratch.numbers.items[subj.idx()];
                if (ms != ABSENT_WORD) fblk.subject = ValueId{ index: ms };
            }

            fblk.terminator.kind = pblk.terminator_kind;
            fblk.terminator.position = pblk.terminator_position;
            fblk.terminator.fields.appendSlice(pblk.terminator_fields.items)?;
            for (slot of pblk.terminator_value_slots.items) {
                const old_val = fblk.terminator.fields.items[slot];
                const mapped = scratch.numbers.items[old_val as usize];
                fblk.terminator.fields.items[slot] = if (mapped == ABSENT_WORD) body.value_count else mapped;
            }
            for (edge of pblk.edges.items) {
                const mt = scratch.block_numbers.items[edge.target.idx()];
                let et = EdgeTarget.init(_.allocator, BlockId{ index: mt });
                errdefer et.~init();
                for (arg of edge.arguments.items) {
                    const ma = scratch.numbers.items[arg.idx()];
                    et.arguments.append(ValueId{ index: ma })?;
                }
                et.proofs.appendSlice(edge.proofs.items)?;
                fblk.terminator.targets.append(et)?;
            }
        }

        body.code.shrinkAndFree(body.code.items.len);
        scratch.recycle();
        return body;
    }
}

fn emitDroppedValues(builder: *FunctionBuilder)! {
    const cur = builder.current_block;
    const dead = builder.createBlock(null)?;
    builder.seal(dead);
    builder.switchTo(dead);
    let i: usize = 0;
    while (i < DROPPED_VALUE_COUNT) : (i += 1) {
        * = builder.undefinedVal()?;
    }
    builder.switchTo(cur);
}

fn readInt64FromFields(fields: []const u32): i64 {
    const bits: u64 = ((fields[1] as u64) << 32) | (fields[0] as u64);
    return @bitCast(bits);
}

// ============================================================================
// Tests (1:1 port of src/aot/ir/finish/tests.rs)
// ============================================================================

pub fn testCallRoundTrip(allocator: std.mem.Allocator)! {
    let builder = FunctionBuilder.init(allocator, 4)?;
    let scratch = FinishScratch.init(allocator);
    const callee = builder.parameter(0);
    const recv = builder.parameter(1);
    const first = builder.parameter(2);
    const last = builder.parameter(3);
    emitDroppedValues(&builder)?;
    const middle = builder.undefinedVal()?;
    std.testing.expect(middle.eql(ValueId.new(4 + DROPPED_VALUE_COUNT)))?;
    const ref_word = (4 + DROPPED_VALUE_COUNT) as u32;
    const args: [3]ValueId = [first, middle, last];
    builder.setPosition(17);
    * = builder.callOp(callee, recv, args[0..], ref_word, ref_word, ref_word, 1)?;
    builder.setPosition(null);
    const empty_args: [0]ValueId = undefined;
    * = builder.callOp(callee, null, empty_args[0..0], null, null, null, 2)?;
    builder.returnValue(null)?;

    let body = builder.finish(&scratch)?;
    const vals = body.blocks.items[0].values.items;
    std.testing.expect(vals.len == 3)?;
    std.testing.expect(vals[1].id.eql(ValueId.new(5)) && vals[1].opcode == .Call)?;
    std.testing.expect(vals[1].position == 17)?;
    std.testing.expect(vals[1].fields.items[0] == 1 && vals[1].fields.items[1] == 0 && vals[1].fields.items[2] == 1)?;
    std.testing.expect(vals[2].id.eql(ValueId.new(6)) && vals[2].opcode == .Call && vals[2].position == null)?;
    std.testing.expect(vals[2].fields.items[0] == 2 && vals[2].fields.items[2] == ABSENT_WORD)?;
}

pub fn testValueInTailPositionKeepsItsMark(allocator: std.mem.Allocator)! {
    let builder = FunctionBuilder.init(allocator, 1)?;
    let scratch = FinishScratch.init(allocator);
    const passed = builder.parameter(0);
    emitDroppedValues(&builder)?;
    const listed = builder.undefinedVal()?;
    const outer = builder.setTailPosition(true);
    const p1: [2]ValueId = [listed, passed];
    * = builder.strcat(p1[0..])?;
    * = builder.setTailPosition(outer);
    const p2: [2]ValueId = [passed, listed];
    * = builder.strcat(p2[0..])?;
    builder.returnValue(null)?;

    let body = builder.finish(&scratch)?;
    const vals = body.blocks.items[0].values.items;
    std.testing.expect(vals.len == 3)?;
    std.testing.expect(vals[1].opcode == .Strcat && vals[1].tail_position)?;
    std.testing.expect(vals[2].opcode == .Strcat && !vals[2].tail_position)?;
    const marked_head = Opcode.Strcat.toWire() | STANDS_IN_TAIL_POSITION;
    let found_marked: usize = 0;
    for (w of body.code.items) {
        if (w == marked_head) found_marked += 1;
    }
    std.testing.expect(found_marked == 1)?;
}

pub fn testNewObjectAndNegativeIntegerAndTemplateRoundTrip(allocator: std.mem.Allocator)! {
    // NewObject
    let b1 = FunctionBuilder.init(allocator, 1)?;
    let s1 = FinishScratch.init(allocator);
    const first = b1.parameter(0);
    emitDroppedValues(&b1)?;
    const second = b1.undefinedVal()?;
    const proto = b1.nullVal()?;
    const layout = second.index;
    const extra: [2]u32 = [5, 4];
    const pvals: [2]ValueId = [second, first];
    * = b1.newObject(layout, extra[0..], proto, pvals[0..])?;
    const empty_u32: [0]u32 = undefined;
    const empty_v: [0]ValueId = undefined;
    * = b1.newObject(layout, empty_u32[0..0], null, empty_v[0..0])?;
    b1.returnValue(null)?;
    let body1 = b1.finish(&s1)?;
    std.testing.expect(body1.blocks.items[0].values.items[2].opcode == .NewObject)?;
    std.testing.expect(body1.blocks.items[0].values.items[3].fields.items[2] == ABSENT_WORD)?;

    // Negative integers
    let b2 = FunctionBuilder.init(allocator, 0)?;
    let s2 = FinishScratch.init(allocator);
    emitDroppedValues(&b2)?;
    const ints: [4]i64 = [-1, std.math.minInt(i64), std.math.maxInt(i64), 3];
    for (c of ints) {
        * = b2.integer(c)?;
    }
    b2.returnValue(null)?;
    let body2 = b2.finish(&s2)?;
    const ivals = body2.blocks.items[0].values.items;
    std.testing.expect(ivals.len == 4)?;
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        std.testing.expect(readInt64FromFields(ivals[i].fields.items) == ints[i])?;
    }

    // Template object
    let b3 = FunctionBuilder.init(allocator, 0)?;
    let s3 = FinishScratch.init(allocator);
    emitDroppedValues(&b3)?;
    const tentries: [2]TemplateString = [
        TemplateString{ cooked: 4, raw: 5 },
        TemplateString{ cooked: null, raw: 6 },
    ];
    * = b3.newTemplateObject(tentries[0..])?;
    b3.returnValue(null)?;
    let body3 = b3.finish(&s3)?;
    const tf = body3.blocks.items[0].values.items[0].fields.items;
    std.testing.expect(tf.len == 5 && tf[0] == 2 && tf[1] == 4 && tf[2] == 5 && tf[3] == ABSENT_WORD && tf[4] == 6)?;
}

pub fn testLongOperandListAndSwitchAndThrow(allocator: std.mem.Allocator)! {
    // Long operand list
    let b1 = FunctionBuilder.init(allocator, 0)?;
    let s1 = FinishScratch.init(allocator);
    emitDroppedValues(&b1)?;
    let parts = std.array_list.Managed(ValueId).init(allocator);
    defer parts.deinit();
    let k: u32 = 0;
    while (k < LONG_LIST_LENGTH) : (k += 1) {
        parts.append(b1.integer(k as i64)?)?;
    }
    std.mem.reverse(ValueId, parts.items);
    * = b1.strcat(parts.items)?;
    b1.returnValue(null)?;
    let body1 = b1.finish(&s1)?;
    std.testing.expect(body1.value_count == LONG_LIST_LENGTH + 1)?;
    const last_v = body1.blocks.items[0].values.items[body1.blocks.items[0].values.items.len - 1];
    std.testing.expect(last_v.opcode == .Strcat && last_v.fields.items[0] == LONG_LIST_LENGTH)?;

    // Switch round-trip
    let b2 = FunctionBuilder.init(allocator, 0)?;
    let s2 = FinishScratch.init(allocator);
    emitDroppedValues(&b2)?;
    const subj = b2.undefinedVal()?;
    const otherwise = b2.createBlock(null)?;
    const third = b2.createBlock(null)?;
    const second = b2.createBlock(null)?;
    const first = b2.createBlock(null)?;
    const cases: [3]BlockId = [first, second, third];
    const keys: [3]i64 = [-1, 0, (@as(i64, 1) << 40)];
    b2.setPosition(3);
    b2.switchOp(subj, keys[0..], cases[0..], otherwise)?;
    const blks: [4]BlockId = [first, second, third, otherwise];
    for (blk of blks) {
        b2.seal(blk);
        b2.switchTo(blk);
        b2.returnValue(null)?;
    }
    let body2 = b2.finish(&s2)?;
    std.testing.expect(body2.block_count == 5)?;
    const term = body2.blocks.items[0].terminator;
    std.testing.expect(term.kind == .Switch && term.position == 3 && term.targets.items.len == 4)?;

    // Throw & handler round-trip
    let b3 = FunctionBuilder.init(allocator, 1)?;
    let s3 = FinishScratch.init(allocator);
    const thrown = b3.parameter(0);
    const handler = b3.createHandler(HandlerRole.catchRole(), null)?;
    const covered = b3.createBlock(handler)?;
    const no_args: [0]ValueId = undefined;
    b3.jump(covered, no_args[0..0])?;
    b3.seal(covered);
    b3.seal(handler);
    b3.switchTo(covered);
    b3.setPosition(9);
    b3.throwValue(thrown)?;
    b3.switchTo(handler);
    b3.setPosition(null);
    const caught = b3.catchValue()?;
    b3.throwValue(caught)?;
    let body3 = b3.finish(&s3)?;
    std.testing.expect(body3.block_count == 3)?;
    std.testing.expect(body3.blocks.items[1].terminator.kind == .Throw && body3.blocks.items[1].terminator.position == 9)?;
    std.testing.expect(body3.blocks.items[1].handler_block != null)?;
    std.testing.expect(body3.blocks.items[2].role == .CatchHandler && body3.blocks.items[2].handler_block == null)?;
}

pub fn testDiamondOrderAndDeadBlocksAndSubjectRenumber(allocator: std.mem.Allocator)! {
    // Diamond order
    let b1 = FunctionBuilder.init(allocator, 1)?;
    let s1 = FinishScratch.init(allocator);
    const cond = b1.parameter(0);
    const join = b1.createBlock(null)?;
    const not_taken = b1.createBlock(null)?;
    const taken = b1.createBlock(null)?;
    const joined = b1.addParameter(join, .Number)?;
    b1.branch(cond, taken, not_taken)?;
    b1.seal(not_taken);
    b1.switchTo(not_taken);
    const c2 = b1.integer(2)?;
    const a2: [1]ValueId = [c2];
    b1.jump(join, a2[0..])?;
    b1.seal(taken);
    b1.switchTo(taken);
    const c1 = b1.integer(1)?;
    const a1: [1]ValueId = [c1];
    b1.jump(join, a1[0..])?;
    b1.seal(join);
    b1.switchTo(join);
    b1.returnValue(joined)?;
    let body1 = b1.finish(&s1)?;
    std.testing.expect(body1.block_count == 4 && body1.value_count == 4)?;

    // Dead block dropped
    let b2 = FunctionBuilder.init(allocator, 0)?;
    let s2 = FinishScratch.init(allocator);
    const entry = b2.current_block;
    const dead = b2.createBlock(null)?;
    b2.seal(dead);
    * = b2.integer(1)?;
    b2.switchTo(dead);
    const dropped = b2.integer(2)?;
    b2.returnValue(dropped)?;
    b2.switchTo(entry);
    const last = b2.integer(3)?;
    b2.returnValue(last)?;
    let body2 = b2.finish(&s2)?;
    std.testing.expect(body2.block_count == 1 && body2.value_count == 2)?;

    // Subject renumbered
    let b3 = FunctionBuilder.init(allocator, 1)?;
    let s3 = FinishScratch.init(allocator);
    emitDroppedValues(&b3)?;
    const iter_v = b3.undefinedVal()?;
    const cleanup = b3.createHandler(HandlerRole.iterationCleanup(iter_v), null)?;
    const cov = b3.createBlock(cleanup)?;
    const empty_a: [0]ValueId = undefined;
    b3.jump(cov, empty_a[0..0])?;
    b3.seal(cov);
    b3.seal(cleanup);
    b3.switchTo(cov);
    b3.returnValue(null)?;
    b3.switchTo(cleanup);
    b3.returnValue(null)?;
    let body3 = b3.finish(&s3)?;
    std.testing.expect(body3.blocks.items[2].subject != null && body3.blocks.items[2].subject.?.eql(ValueId.new(1)))?;
}

pub fn testSsaUndefinedOrderingAndScratchRecycle(allocator: std.mem.Allocator)! {
    // SSA undefined stands first in block
    let b1 = FunctionBuilder.init(allocator, 0)?;
    let s1 = FinishScratch.init(allocator);
    const v0 = b1.createVariable(null)?;
    const r0 = b1.readVariable(v0)?;
    const c1 = b1.integer(1)?;
    const parts: [2]ValueId = [c1, r0];
    * = b1.strcat(parts[0..])?;
    b1.returnValue(null)?;
    let body1 = b1.finish(&s1)?;
    const vals = body1.blocks.items[0].values.items;
    std.testing.expect(vals.len == 3)?;
    std.testing.expect(vals[0].opcode == .Undefined && vals[1].opcode == .Integer && vals[2].opcode == .Strcat)?;
    std.testing.expect(body1.checkStream())?;

    // Recycle keeps cleared lists under limit
    std.testing.expect(s1.is_reached.items.len == 0 && s1.is_reached.capacity > 0)?;
    std.testing.expect(s1.numbers.items.len == 0 && s1.numbers.capacity > 0)?;

    // Recycle drops oversized lists
    let s2 = FinishScratch.init(allocator);
    s2.is_reached.ensureTotalCapacity(MAX_SPARE_BLOCKS + 1)?;
    s2.block_numbers.ensureTotalCapacity(MAX_SPARE_BLOCKS + 1)?;
    s2.numbers.ensureTotalCapacity(MAX_SPARE_VALUES + 1)?;
    s2.order.ensureTotalCapacity(MAX_SPARE_BLOCKS + 1)?;
    s2.stack.ensureTotalCapacity(MAX_SPARE_BLOCKS + 1)?;
    let b2 = FunctionBuilder.init(allocator, 0)?;
    let body2 = b2.finish(&s2)?;
    std.testing.expect(body2.checkStream())?;
    std.testing.expect(s2.is_reached.capacity == 0)?;
    std.testing.expect(s2.block_numbers.capacity == 0)?;
    std.testing.expect(s2.numbers.capacity == 0)?;
    std.testing.expect(s2.order.capacity == 0)?;
    std.testing.expect(s2.stack.capacity == 0)?;
}
