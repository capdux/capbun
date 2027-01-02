# Bun.js 1.3.14 (Zig) → 100% 纯 CP 语言重构开发指令与工作流指南（精炼常驻版）

> **历史完整背景归档**：长篇背景说明、早期教程与历史模板已归档至 `GEMINI_H.md` 与 `AGENTS_H.md`。本文件作为主智能体与子智能体每步自动加载的唯一常驻核心准则，保持高度精炼以节省 Token。

---

## 一、 核心使命与角色定位

- **核心目标**：将 **Bun.js 1.5 (`src/**/*.zig`)** 100% 重构为 **纯 CP 语言 (`.cp`)**，利用 CP 语言的借用检查（Borrow Checker）、单写多读排他安全（`*this`/`this`）、所有权转移（`own`/`move`）与 `unsafe {}` 显式收窄，根除悬垂指针与内存泄漏。
- **单模块交付标准（4 项硬门禁）**：
  1. **原文件备份**：转换 `<stem>.zig` 前，若 `<stem>_.zig` 不存在，先备份 `cp <stem>.zig <stem>_.zig`（**严禁覆盖已存在的 `<stem>_.zig` 原始备份**）。
  2. **编译与语法校验**：`cpc --lib <stem>.cp -o <stem>.zig && vendor/zig/zig ast-check <stem>.zig` 必须 0 报错通过（且不生成多余 `.zig.map` 入库）。
  3. **静态零违例门禁**：`.cp` 源码中必须满足：
     - **0** `zig { ... }` 逃逸块；
     - **0** `var` 变量声明（仅限 `const` 与 `let`）；
     - **0** `.@"0"` / `.@"1"` 元组属性访问（必须使用 `t[0]` 或 `let [a, b] = t`）；
     - **0** `*anyopaque` / `?*anyopaque` / `*any!` / `*any!?`（必须使用 `*!` 或 `*!?` 或 `*void` / `?*void`）。
  4. **代码膨胀率门禁**：`<stem>.cp` 行数不得超过 `<stem>_.zig` 原始行数的 **+20%**（`<= 1.2x`）。

---

## 二、 严格操作纪律与工具路由 (CRITICAL)

1. **强制工具映射**：
   - **修改/新建源码文件**：优先调用 `edit_file` / `write_file`，或通过 `scripts/zig2cp_prep.py` 批量生成初稿后再用 `edit_file` 精修。
   - **阅读文件**：调用 `read_file`（指定 `StartLine`/`EndLine`）；对于 `> 800` 行的大文件或批量小文件，允许用 `run_command` 执行 `rg -n` 提取结构大纲或批量预览。
   - **代码检索与编译验证**：调用 `run_command` 执行 `rg -n`、`find`、`cpc`、`vendor/zig/zig ast-check` 等，支持管道（`|`）与重定向（`>`、`2>&1`）。
2. **清理与临时文件规范**：
   - 所有临时探测文件、最小复现用例统一存放在 `temp/` 目录（Git 已忽略），严禁污染项目根目录或 `/root/`。
   - 具备直接清理 `temp/`、`bin/`、`.cap/` 下临时产物的完全权限，无需向用户确认。
3. **编码与汇报中性化规范**：
   - 在撰写 `SESSION.md`、`DEVLOG.md` 及对话汇报时，使用中性工程术语（用「异常边界防护 / 畸形报文校验」替代含 attack/exploit 词汇，用「资源耗尽防护」替代 bomb/flood，用「终止生命周期」替代敏感进程控制词）。
   - 避免将测试夹具中的大段 Base64/证书/构造载荷打印到上下文中。
   - 交互语言统一使用**中文**。
4. “针对 > 800 行的大文件，推荐优先使用 rg -n "^(pub\s+)?(fn|class|export|const)\s+" <path> 秒级提取全局结构与方法大纲，再精准使用 read_file 查阅目标实现，消除跨 800行多次分段读取的往返开销。”
5. “修改超过 2000 行的文件时，禁止单回合多次调用编辑工具，必须一次性合并修改（或先拆分子模块）”
6. "资源纪律：编译并发≤24（ninja 已自动限流，严禁绕过），测试禁止 --parallel、并发≤2；"

---

## 三、 四线文档冷热分离与 Git 原子提交铁律

### 1. 四线文档冷热分离（仅主智能体维护，子智能体严禁修改）

- **热日志文件（仅记录当日活动）**：
  - `SESSION.md`：**交互审计铁律（严禁丢失或错配）**——必须按时间顺序**逐条实时对齐记录**：
    1. **用户完整指令 <-> 主智能体关键回应**：每一条用户指令/提问都必须与主智能体的对应回应成对记录、严格对齐，严禁只写波次代码总结而遗漏用户交互，严禁指令与回应错配；
    2. **跨 AGY 通信（如 `bun_agy <-> cp_agy`）**：每一次工单发送（Task ID、repro 路径、问题摘要）与每一次结单接收（修复结论、本地复现验证、`ack` 状态）都必须成对对齐记录，严禁遗漏或张冠李戴；
    3. **严禁覆盖或删减**历史交互记录。
  - `CHANGELOG.md`：按里程碑追加新增/修改的 `.cp`、`.zig`、`_.zig` 文件清单。
  - `DEVLOG.md`：按里程碑追加核心技术方案、语法 lowering 经验与问题解决思路。
- **冷归档文件**：超过当日的历史记录归档至 `SESSION_H.md`、`CHANGELOG_H.md`、`DEVLOG_H.md`（永久保留）。
- **记录节奏**：用户指令/主智能体回应与 `cp agy` 双向通信必须在当轮/当阶段**实时**写入 `SESSION.md`（不得丢失）；其余模块迁移按阶段性里程碑（每完成 1~3 个子目录）集中汇总写入一次，90% 火力集中于代码攻坚。

### 2. Git 原子提交铁律（仅主智能体执行）

1. **阶段里程碑自动提交**：每完成一个完整子目录或一批模块闭环验证后，自动完成 Git 提交。
2. **先写全文档**：提交前先更新 `SESSION.md`、`CHANGELOG.md`、`DEVLOG.md`。
3. **一次性暂存与提交**：精确 `git add` 变更的源码与文档（注意排除被 `.gitignore` 忽略的 `*.zig.map`），只执行唯一 **1 次** `git commit`。
4. **提交后绝对止步**：严禁 `--amend`，严禁事后补充二次提交。

---

## 四、 与上游 `cp agy` 跨智能体异步双向通信协议

1. **标准操作指令**：`/root/.agy/comm/COMM.md`文件，熟悉多AGY通信机制与指令。
2. **职责边界与多 AGY 隔离铁律**：

- 当前项目名称为`bun`，agy名称为`bun_agy`。
- **主智能体 (`bun_agy`) 与子智能体严禁直接修改 `/data/dev/cp/cpc/src` 编译器源码！**
- 所有 `cpc` 编译器 Bug 或缺失特性，必须且只能通过 `COMM.md` 中约定的方式提交给上游 `cp agy` 修复。
- **自动唤醒与认领**：一旦被 `agy-comm.service` 唤醒或收到新任务通知，立即执行如下脚本读取：
  `python3 ~/.agy/comm/task_queue.py unacked --agent bun_agy --json`
- **工程实践缺陷与优化主动提单铁律（CRITICAL）**：在编写与重构 50 余万行 CP 代码的工程实践中，**一旦发现任何 `cpc` 编译器的隐藏缺陷、代码生成漏洞、安全隐患（如 RAII 漏注入、`move`/借用分析缺口）或语法/工具链可优化改进点，即使当前可通过变通绕过，也必须第一时间提炼最小可复现用例（`/data/dev/cp/temp/repro_<name>.cp`）并向 `cp agy` 提单报告**，严禁“绕过即忘”，持续反哺打磨 CP 编译器生态。

3. **遇到`cp`编译器缺陷时的标准上报流程（绝不单点死锁、绝不用非标语法绕过）**：

- 单个文件编译修复尝试不超过 **5 轮**（Token 熔断安全阀）；
- 提炼 `<= 10` 行最小可复现代码写入 `/data/dev/cp/temp/repro_<name>.cp`；
- 调用投递脚本：
  ```bash
  python3 /root/.agy/comm/task_queue.py submit --id "task-bun-YYYYMMDD-<slug>" --repro "/data/dev/cp/temp/repro_<name>.cp" --error "简明报错说明与代码生成根因定位" --by "bun_agy"
  ```
- 将受阻文件标记为 `BLOCKED`（保留原 `<stem>.zig` 不被破坏），立即切换迁移下一个无依赖模块。
- 在当前下游代码中，使用 `zig { ... }` 原生逃逸块包裹该疑难逻辑，或打上 `// TODO(cpc): [task-id] 待上游支持后重构`。
  **绝不死等，立即继续推进后续文件或整个模块的宏观编译与测试！**

4. **查看看板状态**：
   ```bash
   python3 /root/.agy/comm/task_queue.py list
   ```
5. **收到 `cp agy` 结单通知时**：必须在对话屏幕显式打印结单详情（Task ID、修复结论、复现验证结果），**第一时间实时追加写入 `SESSION.md`**，并立即用新 `cpc` 编译解封此前 `BLOCKED` 的文件。

- 将受阻文件标记为 `BLOCKED`（保留原 `<stem>.zig` 不被破坏），立即切换迁移下一个无依赖模块。

---

## 五、 Token 极致节省与子智能体并行调度 5 大铁律 (CRITICAL)

为防止配额因长上下文累积而快速耗尽，主智能体与子智能体必须严格执行以下 5 大铁律：

1. **铁律 1：并发上限 `<= 2` + 「用完即弃」短生命周期子智能体（严禁跨批次 `send_message` 复用！）**
   - 同时运行的子智能体严格限制在 **最多 2 路**。
   - **彻底禁止通过 `send_message` 向已完成上一批任务的子智能体追加新目录批次**！复用子智能体会使历史上下文膨胀至 200k~300k Tokens/step（$O(N^2)$ 平方级消耗）。
   - 每批任务必须通过 `invoke_subagent` 启动**全新子智能体**（从 0 上下文起步），单次任务控制在 **30~50 步以内**完成即结束。
2. **铁律 2：预转换脚本先行（`scripts/zig2cp_prep.py`）+ `edit_file` 精修**
   - 对待迁移的 `.zig` 文件，子智能体第一步优先运行：
     ```bash
     python3 scripts/zig2cp_prep.py <file1.zig> <file2.zig> ...
     ```
     该脚本自动创建 `<stem>_.zig` 备份并生成完成 80% 机械语法转换的 `<stem>.cp` 初稿。
   - 子智能体随后运行 `cpc --lib` 定位剩余的 15%~20% 语义/结构问题，并用 `edit_file` 精准修复，避免让大模型从零手写上千行重复代码（节省 70% Output Tokens）。
3. **铁律 3：工具调用批处理化（Batch Read / Parallel Edit / Single-Command Verify）**
   - 严禁对 10~50 行的小文件逐个串行执行 `read_file` → `write_file` → `cpc`。
   - 必须一次性批量预转换、同一轮并行调用多个 `edit_file`/`write_file`、并用单条 `for` 循环命令一次性完成整批文件的 `cpc --lib` 与 `zig ast-check` 验证。
4. **铁律 4：内置精炼语法速查，免除重复全文读取 `/data/dev/cp/cp_agent_ref.md`**
   - 子智能体直接使用下方的「第六节：CP 纯化语法与 `cpc` 代码生成速查表」，**严禁在子智能体启动时全文读取 57KB 的 `/data/dev/cp/cp_agent_ref.md`**；仅当遇到生僻语法时才用 `rg -n` 按行检索 `/data/dev/cp/cp_agent_ref.md`。
   - 注意：子智能体 Prompt 中不要直接包含复杂正则字符串（静态正则扫描统一由主智能体在验收阶段执行）。
5. **铁律 5：配额耗尽（Quota Exhaustion 429）自主定时恢复**
   - 若遇到 `RESOURCE_EXHAUSTED (code 429): ... Resets in XhYmZs`，主智能体计算重置秒数 + 120 秒缓冲，调用 `schedule(DurationSeconds=..., Prompt="配额已重置，请检查状态并继续迁移")` 注册单次唤醒定时器后立即休眠结束轮次。

---

## 六、 CP 纯化语法与 `cpc` 代码生成实战速查表（旧版；与第七节冲突处以第七节为准）

1. **模块导入**：

- `import std from "std";`、`import Foo from "./foo.cp";`（严禁 `@import(...)`），存在cp文件，
  优先import cp文件，只有在无cp文件，只有zig文件的特殊情况下，才能import zig文件。

2. **变量与常量**：
   - 仅用 `const`（只读）与 `let`（可变）；**严禁 `var`**，**严禁 `let mut`**。
   - 注意：`err` 是 CP 关键字（用于声明错误集 `err MyError { ... }`），**严禁将变量、参数或 `catch |e|` / `.err e =>` 的载荷命名为 `err`**（统一命名为 `e`）。
3. **类型与指针**：
   - 原始无类型指针：`*!`（非空，对应 `*anyopaque`）、`*!?`（可空，对应 `?*anyopaque`）或 `*void` / `?*void`。
   - 可空类型指针：注意优先级！`*T?` 会被解析为「指向可空 `T` 的非空指针 `*(T?)`」；**可空指针必须写为 `(*T)?` 或 `?*T` 或 `*T!?`**。
   - 多元素裸指针切片：`[*]u8!` / `[*]const u8!`；对其进行切片 `ptr[0..len]` 或解引用 `ptr.*` 或 `@ptrCast`/`@alignCast` 必须包裹在 `unsafe { ... }` 块中。
   - 空切片初始化：若需要空可变切片 `[]T`，在模块顶层声明 `let empty_x: [0]T = [];`，使用 `empty_x[0..0]`。
4. **结构体、枚举与联合体**：
   - 文件级根结构体：`@root struct Foo { ... }`（或 `pub struct Foo { ... }`）。
   - 位域/紧凑结构体：`@packed(u8) pub struct Flags { ... }`；C ABI 结构体：`@c pub struct CStruct { ... }`；不透明类型：`@opaque pub struct Opaque {}`。
   - **重要 lowering 规则**：`struct` 或 `enum` 内部嵌套的二级子结构体（如 `pub const Sub = struct { ... };`）或包含 CP 语法的复杂 `pub const` 初始化器，会被 `cpc` 原样输出而不经过 CP 表达式 lowering。**必须将二级子结构体或复杂常量提升到模块顶层声明（`pub struct Sub { ... }`），再在父结构体内写 `pub const Sub = TopLevelSub;`**。
   - 若联合体含名为 `name` 的字段（如 `name: Data`），使用 `pub union(enum) Foo` 声明，避免与 `pub enum` 自动生成的 `pub fn name()` 方法冲突。
5. **函数与方法接收者**：
   - 接收者规范：在 `enum`（及最新规范下的类型方法）中，只读实例方法省略接收者形参、在函数体内通过 `_`（或 `_.field`）访问当前实例；可变实例方法首参写 `*_`；静态方法必须显式标注 `static fn`（`enum` 内部成员默认 `pub`，禁止在 `enum` 内写冗余 `pub`）。对于兼容 `*this` / `this` 的 `struct`，若遇 `E0121`，一律切换为省略只读接收者 + `_` / `*_`。
   - 无返回值函数：直接省略 `: void`（若可能返回错误写 `fn foo()!`）。
   - 具名可变参数：形参需在函数体内修改或作为可变借用时，写为 `param: *T`（或在函数首行 `let p = param;`）。
   - 编译期参数修饰：写 `comptime T: type`（**不要写 `@comptime`**）。
   - 线程局部变量：写 `@tls pub let x: T = ...;`（**`@tls` 必须放在 `pub` 之前**）。
   - 值传递可变参数：函数体内需修改按值传入的参数时，声明为 `mut param: T` 或在函数首行 `let p = param;`。
   - 单参数 `.slice(arg)` 调用：对自定义类型调用单参数 `obj.slice(arg)` 会被 `cpc` 当作数组切片 `[arg..]`，请改写为 `const sliceFn = Type.slice; sliceFn(obj, arg)`。
6. **控制流与运算符**：
   - 布尔逻辑：严格使用 `&&` 与 `||`（严禁 `and` / `or`）；空值合并使用 `??`（或 `orelse`）。
   - 错误传播：后缀 `expr?`（替代前缀 `try expr`）；错误捕获 `expr catch val` 或 `expr catch |e| { ... }`。
   - 可选值解包：语句级支持 `if (val := opt_expr) { ... }`、`while (val := opt_expr) { ... }`；注意在**表达式位置**（如 `const x = if (...) a else b`）不要使用 `:=`，请先声明 `let x = ...; if (val := opt) { x = ...; }`。
   - `switch` 语法：枚举/联合体分支写 `.tag => |payload| ...` 或 `.tag payload => ...`；注意当 `switch` 赋给 `u8`/`u32` 等无符号整数变量时，字面量分支写 `@as(u32, 0)` 避免默认推导为 `i32` 触发 `E0207`。
   - 结构体字面量：`Foo{ a: 1, b: 2 }` 或匿名 `{ a: 1, b: 2 }`（字段名不加前导点 `.a = 1`）。
   - 标识符转义：遇到 CP 关键字作为字段/方法/枚举名（如 `in`, `as`, `let`, `import`, `arena`, `from`, `impl`, `meta`, `macro`, `err`, `type`），必须转义为 `@"in"`, `@"arena"`, `@"macro"` 等。

---

## 七、 新版 `cpc` 语法规则（cp agy 2026-11-14 下发；与第六节冲突时**以本节为准**）

完整速查与踩坑清单见 **`/data/dev/cp/CP_PITFALLS.md`**（约 3KB，子智能体启动时只读它，不读 `cp_agent_ref.md`）。要点：

1. **接收者**：禁 `self`/`this`；体内用 `_`；只读省略首参（写 `(_)` 报 E0123）；修改字段/`init` 写 `*_`；转移所有权 `move _`。
2. **形参**：只读 `v: T`；可变 `v: *T`；`move v: T` / `own v: T`；禁 `*v: T` / `mut v: T` / `let v: T`。
3. **局部变量**：仅 `const`/`let`；忽略返回值写 `* = expr;`（禁 `_ = expr;`）。
4. **返回类型**：有返回值必须 `): T`；void 全场景省略 `: void`（`*void` 保留）。
5. **类型修饰**：可选后缀 `T?`（禁 `?T`）；错误联合 `T!` / `T!E`；禁 `any`，泛型推导用 `auto`。
6. **条件/循环**：禁 `|capture|`；只读 `if (v := opt)`、`while (v := it.next())`；可变 `if (*v := opt)`；`for (v of arr)` / `for (*v of arr)` / `for (move v of arr)`（无需写 const/let）；`while (..) : (i += 1)` 合法。**`let v = e` 形式 cpc 不支持**。
7. **C-FFI**：`@c { fn foo(a: i32): i32; struct bar {..} enum baz: c_int {..} }`，导出 `pub @c {..}`，块内不写 `pub`/`extern`。
8. **可见性**：struct 字段/方法、enum 方法默认 `pub`（删多余 `pub`），静态方法 `static fn`；空切片 `= []`（禁 `&.{}`）。
9. **std**：删除 `const std = @import("std");`，直接用 `std.*`；严禁为调 std 用 `zig {}`。
10. **编译宏**：`@is_nest` 替代 `@is_beam`。
11. **一等公民内置类**：`JSON` 与 `RegExp` 已作为全局一等公民内置类（无需 `import`，且与 Bun 100% 同构）。直接使用 `JSON.stringify(val)`、`JSON.parse<T>(str)`、`JSON.parse(str)` 以及 `/pattern/flags` 或 `new RegExp(pattern, flags)`。废除早期遗留的 `@json_parse`。

## 八、 Token 节省固化铁律（2026-11-14 追加，主/子智能体必须遵守）

1. **工具链**：
   - `python3 scripts/zig2cp_prep.py <a.zig> ...`：备份 + 按第七节规则机械转换（接收者、返回类型、`|capture|`、`?T`、`try`、struct/err 声明等）。
   - `/data/dev/cp/cap/bin/cpc fix <file.cp>`（或 `cpc check --fix`）：利用编译器内置修复能力自动完成 `E0101`..`E0104`, `E0115` (`?T`->`T?`), `E0116` (`:`), `E0118` (`|v|`), `E0119`, `E0120` (`* =`), `E0121` (`*_`), `E0122`, `E0123`, `E0126` 的多轮就地机械修复。
   - `cpc check --brief <file.cp>` / `python3 scripts/cpc_brief.py -n 8 <a.cp> ...`：聚合去重诊断模式，折叠 `cascade_of` 连带错误；一条命令完成 `cpc check --json --brief` 提取 + `cpc --lib` 编译 + `ast-check` + 4 门禁。**严禁**直接查看 `cpc` 原始报错（单次 40~70KB）。
2. **踩坑表驱动**：子智能体 Prompt 只写「读 `/data/dev/cp/CP_PITFALLS.md`、按其 C 节工作流执行」+ 目标文件与门禁，不再内联长篇语法说明。发现新坑由主智能体追加一行到 `/data/dev/cp/CP_PITFALLS.md`（子智能体可在汇报中提交）。
3. **步数熔断**：子智能体单文件 ≤ 50 步仍未过门禁 → 汇报 `BLOCKED` 并停止；>2,500 行大文件按函数段拆给多个全新子智能体；同类错误一次修完整个文件再重编，禁止逐条编译。
4. **主智能体禁止轮询**：不得为“看进度”解析子智能体 transcript / 重复 `manage_subagents list`；只等 `send_message` 唤醒。收到汇报后由主智能体自己用 `cpc_brief.py` 一条命令验收。
5. **汇报精简**：阶段汇报只给 3~5 行数字（模块数、闭合目录数、膨胀率区间）；`SESSION/CHANGELOG/DEVLOG` 用单行条目追加，不重复叙述；每 3~5 个模块（或闭合一个目录）提交一次。
6. **配额耗尽（429）**：计算重置秒数 + 120 秒，`schedule` 单次唤醒后立即结束轮次，唤醒后重派全新子智能体（不复用旧的）。
7. **存量净化**：已迁移 `.cp` 若含旧写法（`this`/`_ = `/`: void`/`?T`/`|capture|`/`zig {}` 取 std 等），在新 `cpc` 全量生效后分批用 `cpc_brief.py` 批量发现并净化，优先于新增迁移前先抽样 3 个目录验证。
8. **`@root struct` 与辅助结构体组织铁律**：
   - 当原 Zig 文件表示根结构体时，文件级的辅助结构体/枚举（如 `Route`, `Type`, `EncodedPattern`, `TinyLog` 等）必须声明在模块顶层（位于 `@root struct Name { ... }` 外部），使 `cpc` 能进行完整的 CP 语法 lowering（`static fn` -> `pub fn`, `: ReturnType` -> `ReturnType` 等）；
   - `@root struct Name { ... }` 仅包裹根结构体自身的字段与自身的方法（如 `initEmpty`, `deinit`, `scan`, `insert`），确保方法体内的 `_` 与 `*_` 能正确绑定到根结构体实例接收者；
   - 严禁将二级子结构体嵌套在 `@root struct` 字段声明中间（会被 codegen 跳过或解析为 field 报错）。

   ### 九、 核心使命践行：利用 CP 借用规则根治 Zig 内存泄漏

   将所有权转移与单写多读排他安全写入主智能体和子智能体核心指令中，作为全量迁移的最高优先级要求：
   - 可变性排他收窄：所有方法严格区分只读（_、v: T）与独占可变（\*_、v: \*T），消除 Zig 中由于指针别名引发的并发数据竞争与悬垂引用；
   - 所有权转移明确化：资源释放与跨状态传递显式标注 move \_ / own v: T，禁止隐式浅拷贝与双重释放；
   - RAII 生命周期保障：配合 defer 资源析构，利用 CP 编译器的严格生命周期分析，彻底消除 Zig 原版 Bun 中的内存泄漏隐患，打造如 Rust 般稳定高健壮的纯 CP运行时。

---

## 十、 全仓收敛期提速增效铁律（2026-11-20 追加，固化防退化）

1. **恢复 3 路互斥并发 + 小包裹快周转**：
   - 在配额允许时保持 **3 路并发**（单路控制在 **15~25 个互斥文件**，避免 35+ 文件长上下文拖慢单轮周期）。
   - 采用**流水线接力**：任意一路交付即独立验收、原子提交并立刻补派下一路，不互等木桶短板。
2. **全仓机械雷区提前静态排雷（打破 Zig 惰性检查洋葱效应）**：
   - 定期用脚本扫描全仓 `.zig` 中的确定性低级生成缺陷（如 `return error.(js_undefined|zero|true|false|null|Empty|Null|Used)`、`(&.{})`、`?[*]u8` 丢失 `const`、`*const *const fn`），以及上游 `cpc` 修复缺陷后对历史受影响 `.cp` 的批量静默重编（`cpc_brief.py -n 4`），一次性消除未来数波才会暴露的隐藏报错。
3. **Zig 编译与校验加速**：
   - 语义检查阶段统一使用 `bun run zig:check`（仅类型/语义检查，不触发 LLVM codegen）。
   - 进入二进制编译联调阶段时，优先使用 **Debug 模式并跳过 LLVM**（如 `--profile=debug` 配合 `-fno-llvm` / 本地快速调试配置）提速，待功能与测试全绿后再跑完整构建。

---

## 十一、 收敛期高频 `cpc` 雷区与子智能体省 Token 指派规范（2026-11-21 固化）

1. **5 类高频机械雷区（主/子智能体主动排雷必查）**：
   - `std.sort.*(..., .{}, ...)` / `std.mem.sort(..., {}, ...)` → 必须先声明 `const empty_sort_ctx: void = undefined;` 再传入 `empty_sort_ctx`（否则报 `parameter 0 'void' cannot cast into '@TypeOf(.{})'`）。
   - `.windows = if (Environment.isWindows) .{...}` → 必须显式补全 `else @as(void, undefined)`（禁省略或 `else null`）。
   - `Output.pretty*` / `Output.print` → 严禁直接传入多行 `\\` 字符串（`cpc` 会拆成多个参数），统一改用 `\n` 转义单行字符串。
   - `XxxCommand.exec(a, b, ...)` → 多参数直接调用会被 `cpc` 截断成 1 个参数，必须提取 `const exec_fn = XxxCommand.exec; exec_fn(a, b, ...)`。
   - `[0]T = []` / `&.{}` → 改为 `= undefined`，切片点用 `arr[0..0]`。
   - `Type!void` / `[][]const u8 = .{ ... }` → 错误联合写为 `: !Type`（禁 `: Type!`），局部数组字面量必须显式定长 `[N]T = [ ... ]`（禁推导为 `[]*anyopaque` / `[][]const u8 = .{`）。
2. **结构性与静默丢弃防护**：
   - **禁止匿名 `struct` 作函数返回类型**（如 `fn foo(): !struct { ... }`），否则 `cpc` 会静默跳过整段父结构体 codegen；必须先提炼具名 `pub struct`。
   - 修改含 `pub struct XxxCommand` 的文件后，验收时用 `rg -n "pub const XxxCommand" <out>.zig` 二次确认导出结构体未被吞掉。
3. **子智能体省 Token 精确指派铁律**：
   - 主智能体派发子智能体前，先给出**精确目录范围 + `rg -n` 命中正则/特征模式 + 1 条 `cpc_brief.py -n 4` 验收命令**，禁止子智能体盲目全目录 `find`/`read_file` 浪费上下文；短任务结束后及时回收或按批次接力，保持最多 2 路并发持续推进。
4. **全仓 `zig:check` 防空跑与提速铁律**：
   - `cpc_brief.py` 失败时必须返回非 0 退出码，严禁在 `FAIL(ast-check)` 时继续串联运行 40 秒的 `bun run zig:check`；
   - 发现任意新模式错误（如 `Type!void`、未定长数组字面量）后，立即用 `rg -n` 一次性扫描全仓 `.zig` 批量排雷，打破“改 1 处 → 等 40 秒”的洋葱循环；
   - 仅修改 `.cp -> .zig` 且无构建配置变更时，可跳过外层 `scripts/build.ts` configure 包装以缩短单轮验证耗时。
5. **运行时/ABI 致命雷区固化（2026-11-21 `bun-debug` 联调沉淀）**：
   - `@c` 联合体值字段：`pub @c union` 必须 `pub` 在 `@c` 前（禁 `export @c union` 或 `@c pub union`），否则引用它的结构体字段会被自动指针化为 `*Union` 破坏 C++ ABI 布局；
   - 错误联合中返回枚举：`!EnumType` 函数体内严禁 `return .tag;`，否则 `cpc` 会降级为 `return error.tag;`，必须显式写 `return EnumType.tag;`；
   - 借用单例防 RAII 自动释放：严禁将带 `.release()`/`.deinit()` 的借用单例（如 `uws.Loop.get()`）绑定到局部 `const`/`let`，避免 `cpc` 自动注入 `defer release()`；
   - 表达式 `if (opt) |x|`：严禁在赋值/字段初始化中使用旧 Zig `= if (opt) |x|`（会被 `cpc` 静默丢弃），统一改写为语句级 `if (x := opt)`。

---

## 十二、 Phase 2 运行时测试与省 Token 提速固化铁律（2026-11-24 自优化合并）

1. **Debug 优先与静默日志防刷屏**：
   - 日常修复与回归验证统一使用 **`bun bd test`**（或当 `build/debug/bun-debug` 已最新时直接调用 `BUN_DEBUG_QUIET_LOGS=1 ./build/debug/bun-debug test` 跳过重复 `ninja` 检查），严禁在单点修复迭代中频繁触发耗时的 `build:release`（仅在阶段收官或 Release 专属验证时构建）。
   - 执行 `bun-debug` 时优先附加 `BUN_DEBUG_QUIET_LOGS=1`，消除数千行 `[sys]`/`[fs]` 调试日志对上下文的污染。
2. **测试输出极简过滤与防卡死熔断**：
   - 批量扫测或回归命令强制包裹 `timeout <N>` 并配合 `--timeout=10000` + `2>&1 | rg "^\(fail\)| pass$| fail$|Ran [0-9]+ tests|panic|SIGSEGV"`，将单次输出压缩至 2~8 行，彻底杜绝 600s 后台挂起与长日志刷屏浪费 Token。
3. **运行时缺陷全仓倍增排雷 + 编译器高频雷区追加**：
   - 每通过运行时测试定位 1 类共性 `.cp` 模式缺陷，立即用 1 条 `rg -n` 扫描全仓 1,295 个 `.cp` 文件一次性清零同类隐患（如：闭区间字符范围 `'0'..='9'` 防半开 `..` 漏掉 `'9'`；枚举字面量关键字转义 `.@"private"` 防 `cpc` 静默丢弃语句；`ArrayBitSet.iterator` 等返回 `&_.field` 的方法禁省略 `_: *const Self` 防按值传参悬垂栈指针；禁将局部函数返回 `struct { ~init() }` 绑定为 RAII 守卫，改用显式 `defer cleanup(...)`）。
4. **`bun bd` 串行构建互斥 + 小批次 `--timeout=5000` 防阻塞**：
   - 当 `bun bd` 正在后台链接 `build/debug/bun-debug` 时，严禁并发启动第二个 `bun bd`；等待期间用 `./build/release/bun test` 摸底独立测试目录，或做 `.cp` 静态排雷 + `cpc_brief.py` + `zig:check`。
   - 摸底含外部网络/子进程挂起风险的集成与 CLI 测试时，强制传 `--timeout=5000` 并限制 `≤ 4` 个文件/批，确保单批在 `timeout 30` 内必然打印 `Ran X tests` 摘要。
5. **Release 解锁 `bun:internal-for-testing` + 复用产物并发扫测**：
   - 使用 `./build/release/bun test` 并发扫测时，统一附加 `BUN_GARBAGE_COLLECTOR_LEVEL=0 BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1`，无需依赖 Debug 构建即可启用 `bun:internal-for-testing`（避免 `ENOENT` 假失败）。
   - 不新开 `--build-dir` 冷构建，而是待一次 `bun bd`/`build:release` 完成后直接并发调用产物二进制运行多路只读扫测（过滤管道使用 `rg -a` 兼容含 `\0` 输出），仅在集中修复多处 `.cp` 后再串行重编一次。
6. **并发测试降拥堵与严禁 `gdb` 挂死铁律（2026-11-25 Phase 3 自优化固化）**：
   - 运行多子进程并发类测试（如 `websocket-server`/`http`）时，在 `bun-debug` 下统一附加 `--max-concurrency=2` 并使用绝对路径 `/data/dev/bun/build/debug/bun-debug`（避免 `cwd` 切换后找不到相对路径 `${BUN}`）。
   - **严禁**在子智能体中对大型 Debug 二进制（`bun-debug`）启动 `gdb`/`lldb` 断点调试（极易因符号加载/断点停顿挂死 15+ 分钟），排查泄漏统一采用静态源码追踪 + 轻量 `-e` 复现探针 + `BUN_DEBUG_<scope>=1`；主智能体发现子智能体 `> 10` 分钟无进展或 `gdb` 驻留时立即回收重派。

---

## 十三、 吸收上游 Bun Rust 版本 Commit 提速固化规则（2026-11-25 固化）

1. **按“净 Diff 合并”替代“逐 Commit 移植”**：
   - 在同一个区段（如 Step 2 / Step 3 / Step 4 小版本区间）内，若同一文件被多个 commit 连续修改，直接按子系统/文件提取 `起点..终点` 的净安全 Diff（过滤 Rust 语法/重构噪声），一次性等价落入 `.cp`，严禁同一文件被反复修改多次。
2. **批量脚本预筛选 + 同构子系统大包分配**：
   - 先用 Python 脚本自动过滤 `clippy`、`cargo`、`windows-stub`、`crate move`、纯 `unsafe`/类型重构等 Rust-only 噪声，仅保留触及逻辑边界、内存生命周期、`defer`/`errdefer`、整数溢出、缓冲区校验的 Diff。
   - 按同构子系统打包（10~20 个文件/路），主智能体保持 2 路并发子智能体，同时主智能体同步承担快速修复/JS-TS/C++ 移植与协调，不闲置等待。
3. **编译与测试分层节奏（吸收期禁止 `bun bd` 防 OOM）**：
   - 子智能体移植期间仅逐文件跑轻量 `python3 scripts/cpc_brief.py -n 8`（4 门禁），不触发全仓构建。
   - **吸收期严禁执行 `bun bd` 链接与 `bun bd test` 并发扫测**（Debug+ASan 链接与多进程测试易耗尽服务器内存导致重启）；阶段收官仅运行轻量 `bun run zig:check`（约 2GB RAM）做全仓语义校验，**同步吸收上游测试文件暂不运行**，待全部吸收至 1.4.5 完毕后再统一构建与回归测试。
4. **仅对非 Rust-only 的 Linux/Windows/跨平台运行时修复吸收**：
   - 跳过 Cargo/clippy/Windows Rust stub crate 搬家 commit；对真正影响 Windows/Linux/跨平台运行时行为与内存安全的修复全部等价吸收。

---

## 十四、 上游 Rust Bun 版本持续跟进、吸收与发布标准流程（SOP）

为保证后续新版本（`bun-v1.4.6` 及以后）能沿用当前已验证的“三路并行 + 逐版锁定”方法持续吸收并发布同版本号 CP-Bun，执行以下标准步骤：

1. **配套脚本**：`scripts/upstream_sync.py`（配合 `scripts/zig2cp_prep.py`、`scripts/cpc_brief.py`）
   - `python3 scripts/upstream_sync.py plan <from_tag> <to_tag>`：切换 `../bun-ref` 至目标版本，过滤 `ci:`/`docs:`/`test:`/`bun check`/`bun lint`/`bun fmt` 等非运行时噪声，按目录统计受影响模块与净 Commit 列表。
   - `python3 scripts/upstream_sync.py sync-tests <to_tag>`：将 `test/` 与 `packages/bun-types/` 与上游目标版本 `rsync --delete` 对齐。
   - `python3 scripts/upstream_sync.py verify <cp_files...>`：批量运行 `cpc_brief.py -n 8` 四项硬门禁，并执行 `bun run zig:check`（5/5 语义校验）。
   - `python3 scripts/upstream_sync.py tag <cp-vX.Y.Z-sync>`：排除 `*.zig.map` 后原子提交并打标。

2. **三路并行吸收分工**
   - **Subagent 1**：`src/install/`、`src/cli/`、`src/resolver/`、`src/sys/`、`src/io/`、`src/glob/`、`src/semver/`。
   - **Subagent 2**：`src/bundler/`、`src/js_parser/`、`src/js_printer/`、`src/css/`、`src/sourcemap/`、`src/ast/`、`src/bake/`。
   - **主智能体**：`test/` 与 `packages/bun-types/` 同步、`http/http2/http3/usockets/ws/tls/sql/jsc/webcore/sqlite`、`scripts/build/deps/*`、`patches/*`，以及统一 `bun run zig:check` 跨模块编译收敛。
   - **硬性纪律**：吸收期内子智能体**严禁**运行 `bun bd` / `bun bd test`（仅跑 `cpc_brief.py`）；全仓语义通过 `zig:check` 后再由主智能体串行执行 `bun bd` 构建与分域测试验证。

3. **发布同版本号 CP-Bun 流程**
   - 完成 `cp-vX.Y.Z-sync` 打标后，运行 `bun bd -p 'Bun.version'` 验证链接与启动；
   - 分域回归核心测试集（`xml`、`yaml`、`sqlite`、`http2`、`tls`、`webcrypto`、`diagnostics_channel`、`bundler`、`install`），修复残余回归后执行最终 `git commit` 与版本标签发布。

---

## 十五、 全仓测试大扫测、集中修正与单次构建提速规范（2026-11-26 固化）

为彻底消除「修 1~2 个小模块就执行一次 `bun bd` 重编」造成的分钟级链接等待浪费，全仓测试收敛严格采用**「大扫测 → 集中修正 → 单次构建回归 → 原子提交推送」**三段式流水线：

1. **阶段 1：大扫测与失败归档（零构建、只读批量）**
   - 直接复用当前 `./build/debug/bun-debug`，运行 `python3 scripts/scan_tests.py`（强制 `BUN_DEBUG_QUIET_LOGS=1`、`--timeout=5000`、单分片 `timeout 45` 防卡死，并自动跳过 `test/cli/lint`、`test/cli/format`、`test/cli/check` 等未引入独立 Rust crate 目录）。
   - 将全仓待测目录的 `(fail)`、`panic`、`AddressSanitizer`、`Ran X tests` 汇总输出至 `temp/test_scan_report.txt`，按源码子系统聚类。

2. **阶段 2：多路大包集中修正（严禁中途 `bun bd`）**
   - **禁止一错一改**：主智能体 + **2 路互斥子智能体**同时认领大包（每路同时修复 **3~5 个子目录 / 20~50 项失败**），集中修改 `.cp` / `.cpp` / `.ts`。
   - 修复期子智能体**严禁运行 `bun bd` 或 `bun bd test`**；修改 `.cp` 后仅用 `python3 scripts/cpc_brief.py -n 8` 通过 4 项硬门禁；若跨多个 `.cp` 文件需确认符号引用，统一跑轻量 `bun run zig:check`（仅类型校验、不触发 LLVM/链接）。

3. **阶段 3：单次集中构建 + 批量回归 + 状态账本与提交推送**
   - 待本大轮 2 路子智能体 + 主智能体修改全部就位后，由主智能体**仅执行唯一 1 次 `bun bd -p 'Bun.version'`** 生成最新 Debug 二进制。
   - 用单条批处理循环（`BUN_DEBUG_QUIET_LOGS=1 timeout 45 ./build/debug/bun-debug test --timeout=10000`）一次性验收本轮全部修改过的目录，实时更新 **`test/stats.md`**（记录已全绿、已修待编、在修与待修队列，重启后优先读取以避免重复测试），随后执行原子 `git commit && git push origin main`，无缝进入下一大轮或最终 `build:release` 发布。
4. 临时文件, 放入当前项目的tmp目录!
5. 测试时, 先扫描收集错误, 集中修改后编译为debug版本, 再扫描收集错误,如此往复循环, 提高效率, 不要一错一改.
6. 测试结果及时写入 `test/stats.md`， 测试通过的， 不要重复测试（除非我下指令）， 浪费token。
7. 每波测试完成， 更新文档， 及时git 提交并push， 固化成果, 然后继续下一波, 不要停。
8. 确保开启并三个子智能体,与主智能体一起工作, 主智能体不可空闲等待,也不可陷入长时间任务. 子智能体收回后立刻新发, 确保三个子智能体在线.
9. **【2026-11-27 3小时审计固化】防 OOM/Token 浪费 4 项铁律**：
   - 所有测试命令必须带 `timeout -k 3 <sec>` 防止 `Bun.spawn` 孤儿进程残留消耗内存/拖慢调度；
   - 已全绿套件写入 `test/stats.md` 后**严禁重复运行**，仅重跑新增/修复套件；
   - 明确缺失上游大型特性（如 `Bun.ModuleGraph`、`node:repl`、`bun lint`、`maxHeadersCount`、`alpnCallback`）直接写入冻结清单，禁止反复排查浪费 Token；
   - 严禁在多路子智能体同时运行 `bun-debug` 扫测期间中途触发 `zig:check` 覆盖 `build/debug/js/`，必须集中在 `bun bd` 前统一校验。
   - **2026-11-27 3h 审计固化**：
     - (a) 批量验收集前用 `ls`/glob 校验精确后缀（`.test.ts`/`.test.js`），避免 `escapeHTML.test.ts` 类误报重跑；子进程会 `cwd` 的测试必须传绝对路径 `/data/dev/bun/build/debug/bun-debug`；
     - (b) 修改 `lexer.cp` 等基础路径后先对照 `_.zig` 核验无符号减法边界再 `bun bd`，防止 `harness.ts` 级重链返工；C++ 修改优先用 `JSC::asString`、`dynamicDowncast`、`uncheckedDowncast`、`tryClearException()`、`PropertyNameArrayBuilder`；
     - (c) 每次 `bun-debug test` 扫测或验收批结束必须使用具名 scope 隔离并按 scope 名称清理：
       ```bash
       U=bt-$$-$RANDOM
       systemd-run --scope --slice=agy.slice --unit=$U \
         -p MemoryMax=16G -p MemorySwapMax=0 -p TasksMax=128 \
         timeout --foreground -k 2 15m <测试命令>
       systemctl stop $U.scope 2>/dev/null || true   # 只清理这次测试派生的进程，不碰其他 agent
       ```

---

## 十六、 千级测试加速收敛与吞吐倍增铁律（2026-11-27 固化）

针对剩余 1,200+ 测试文件收敛慢的瓶颈，固化以下 5 项强制提速手段：

1. **脚本秒级预筛冻结项，绝不人工逐个排查缺依赖**：
   - 用单条 `rg`/Python 脚本一次性扫描 `test/` 下的外部未安装 npm 包导入（`ws`、`svelte`、`happy-dom`、`lodash`、`mysql2`、`sharp`、`@grpc/grpc-js`、`filenamify` 等）、在线 `bun install` 测试及 `node-gyp` 缺失头文件用例，直接批量归档为冻结项写入 `test/stats.md`，禁止派发子智能体重复排查。
2. **「扫绿清库」与「扫修一体大包」双轮驱动（砍半往返轮次）**：
   - 取消「先派只读分析、再派修改」的二段式派发（仅在 `bun bd` 链接窗口使用只读/静态扫描）；平时子智能体直接领**扫修一体大包**（每路同时认领 5~10 个文件、15~30 处失败，一次改完并全部通过 `cpc_brief.py`）。
   - **批量清库存**：`bun bd` 构建完成后，用 4~6 路并发短超时扫测（`timeout -k 3 30`，`--timeout=5000`）快速横扫未登记的 `test/cli/`、`test/bundler/`、`test/js/{bun,node,web}/`、`test/regression/issue/`，10 分钟内把事实上已 `0 fail` 的数百个文件一次性划入 `test/stats.md` 已绿清单，只把真正仍 fail 的少量文件留给修复子智能体。
3. **按「全仓共性根因」聚类横扫，而非按单测文件逐个磨**：
   - 从扫测报告中按报错签名聚类（如同类 `ERR_INVALID_ARG_TYPE`、`Proxy`/深递归栈溢出、`PathBuffer` 越界、`.slice()`/`toNumber` 校验），1 个子智能体一次修复同一子系统全部同类问题，避免同一模块被反复修改 5~6 轮。
4. **Release 辅助快筛 + Debug+ASan 精准复核**：
   - 对含大量子进程启动或重循环的套件（`test/cli/`、`glob/stress`、`s3`、`cp -n`），Debug+ASan（`-O0`）单进程开销大易假超时；可用 `./build/release/bun test`（配 `BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1`）先做逻辑层极速筛选，确认逻辑通过后再用 `bun-debug` 做最终 ASan 复核（集中修改 15~25 个文件才重编 1 次 `bun bd`）。
5. **保持 2 路高密度互斥并行 + 30 分钟强制熔断回收**：
   - 严格保持 2 路子智能体同时在线、修改目录完全互斥；若任意子智能体运行超过 30 分钟或陷入反复试错，立即 `manage_subagents kill` 收回并拆分更小包重派。
6. **2026-11-27 11:13 3h 审计固化**：
   - **(a) 验收输出精确抽取**：`rg -E` 为 encoding 参数而非 ERE，过滤测试汇总严禁加 `-E`；对批量验收后仍 FAIL 的文件，统一用单条命令 `rg -A 6 "\(fail\)"` 抽取精确断言行后再派发子智能体，避免盲查浪费 Token。
   - **(b) `stats.md` 逐路径实名制**：新增全绿套件必须在 `test/stats.md` 写出完整文件路径或明确文件名列表（禁止仅写「XX 个」总数缩写），确保自动化对账脚本零遗漏去重。
   - **(c) 构建窗口零空转**：主智能体跑 `bun run zig:check` / `bun bd` 期间，2 路并发全部派给纯只读分析子智能体（不写文件），构建完成即刻切换写入，最大化压缩端到端周期。
7. **2026-11-27 11:14 战略升级（96 核多路并发扫绿 + 实名建账 + 错误聚类）**：
   - **(a) 多核并发横扫**：本机具备 96 核 / 125GiB 内存，禁止再用单核 `for` 循环慢吞吞扫测！全仓摸底必须使用 `xargs -P 16`（`timeout -k 2 12`、`--timeout=5000`），几分钟内扫完上千文件，先将所有容易通过的测试全部测通。
   - **(b) 100% 实名路径账本**：所有通过的测试文件必须以完整相对路径写入 `test/stats.md`（或配套机读清单），严禁仅写总数缩写，确保任何时刻通过率/剩余数 100% 精确可算。
   - **(c) 失败签名聚类集中攻关**：横扫结束后先用脚本按 `(fail)` / `error:` / `panic:` 签名自动聚类归类，再按错误类别批量派发子智能体集中根治。
8. **2026-11-27 14:16 3h 审计固化（共性雷区静态清零 + Harness 阻塞优先解锁）**：
   - **(a) 全仓共性编译器/语义雷区一次性清零**：发现如 `if (cp_match_tag(..., unreachable))` 或「无 `*_` 值接收者返回内部切片（Use-After-Return）」类系统性缺陷时，直接脚本扫全仓 `.cp`/`.zig` 一次清零并向 `cp_agy` 提单从编译器根除，效率远超按单测逐个排查。
   - **(b) 共享 Harness 阻塞优先解锁**：当整目录几十个用例同报构建/环境错时（如 `node-napi-tests` 55 文件卡在 `harness.ts` 头文件版本），优先修通 harness 即刻收割整目录 90%+ 通过率。
9. **2026-11-27 15:59 3h 审计固化（编译器缺陷提单后全仓静态扫描重编 + 静默诊断防刷屏）**：
   - **(a) 提单修复后全仓静态扫雷重编**：向 `cp_agy` 提单修复共性 codegen 缺陷（如 `task-bun-20261127-zero-arg-call` 零参外部调用丢 `()`）结单后，立即用 `rg` 扫描全仓 `.zig` 受波及文件（如 5 个 BoringSSL `.cp`），批量用新版 `cpc` 一键重编净化，零修改成本消灭隐性 bug。
   - **(b) 诊断命令强制 `BUN_DEBUG_QUIET_LOGS=1`**：只读运行 `bun-debug test` 排查报错时，必须显式设置 `BUN_DEBUG_QUIET_LOGS=1`，杜绝 `[sys] openat` / `[fs]` 调试日志刷屏截断关键 `error:` 行而浪费二次复跑。
   - **(c) 严禁空口汇报后台动作**：任何提及"已启动 `bun bd` / 子智能体"的回复，必须在当轮已实际发出对应工具调用，绝不允许只输出文字而漏调工具。
10. **2026-11-27 18:59 3h 审计固化（只读诊断/写手接力 + 全局根因优先收割）**：
    - **(a) 只读分析与写手精准接力**：在 `bun bd` 构建或批量验收窗口期保持 1~2 路只读分析子智能体深挖未闭合目录并直接输出 `file:line` FixPlan，主智能体收到后即刻派发写手落地并在下一轮 `bun bd` 批量合入验证，避免写手空转或互相踩踏构建产物。
    - **(b) 优先收割全局共性根因**：遇到跨多套件的共性缺陷（如 `isASANEnabled()` 缺失导致 `test.skipIf(isASAN)` 失效、`runtime.cp` 静态空集合地址不等导致 `BUN_DESTRUCT_VM_ON_EXIT=1` SEGV、`dns.cp` 同步回调前未递增计数导致 UAF），优先一次性根治并扫平所有同类调用点，单点修复即可连片转绿多个测试文件。
11. **2026-12-01 20:10 3h 审计固化（防负载雪崩并发管控 + 大批量合并编译）**：
    - **(a) 重型/集成目录严控并发与符号化开销**：含多线程子进程（`node-MainThread` / `bun test` 嵌套 spawn）的目录禁止 `-P 8`/`-P 16` 并发扫测，统一降为 `-P 3` 并配合 `timeout --foreground -k 3 40` 与 `ASAN_OPTIONS=symbolize=0`，防止系统负载飙升与 `llvm-symbolizer` 内存雪崩。
    - **(b) 攒批编译摊薄 `bun bd` 成本**：2 路互斥写手尽量合并 10~15 个以上修复后再执行 1 次 `bun run zig:check && bun bd`，避免每 3~5 个文件就重编译链接一次。
12. **2026-12-01 23:10 3h 审计固化（Builtin 解析保留词规避 + Debug+ASAN 分层复测策略）**：
    - **(a) `src/js/` Builtin 禁 `.call`/`.apply`**：JSC builtin 解析器将 `.call`/`.apply`（含 `Reflect.apply`）视为保留语法并报错 `Unrecognized token 'call'/'apply'`；跨原型调用统一改用 `.bind(thisArg)(...)`。
    - **(b) 分层复测避免伪失败与环境干扰**：`--compile`/4GiB 类重型测试先用 `--timeout 45000` 区分纯 Debug 体积耗时与真缺陷；依赖 `test/leaksan.supp` 的泄漏检测测试（如 `worker-entry-point`）须保留默认 `ASAN_OPTIONS` 符号化（不传 `symbolize=0`）；`install` 自动安装测试须设置 `TMPDIR=/tmp BUN_TMPDIR=/tmp` 避开工作区祖先 `node_modules`。
13. **2026-12-02 提速战略固化（Release 无 ASAN 高速扫测 + `/data/dev/bun-ref` 子系统对照同步）**：
    - **(a) Release 快速二进制收割纯性能超时**：使用 `bun run build:release` 生成独立 `./build/release/bun`（不覆盖 `./build/debug/bun-debug`），集中扫测高并发/重循环/GC 压测与非 `bun:internal-for-testing` 套件（实测将 `timer-gc-roots`、`setInterval`、`domjit`、`glob/leak`、`text-encoder`、`02499`、`28756`、`09041` 等 56~330s 超时用例压至 0.67~7s 秒过）；`build/debug/bun-debug` 专留作 ASAN/UAF/内存泄漏与 `internal-for-testing` 专项校验。
    - **(b) 对照 `/data/dev/bun-ref` 按子系统批量对齐**：遇到测试已升级至 `v1.4.4`/`v1.4.5` 而 `src/` 仍停留在 `v1.3.14` 导致的批量失败（如 `cli/install`、`bundler`、`web`），禁止单点盲猜，优先由只读子智能体对照 `/data/dev/bun-ref` 提交历史定位 PR 级共性根因后批量移植至 `.cp`。
    - **(c) `1~5 fail` 低尾差聚类收割 + 显式冻结降噪**：在 `Release` 横扫全目录后，优先按 `1~5 fail` 聚类由只读分析 + 写手接力精确对点；对 `bun:internal-for-testing` 留待 `bun-debug` 复测，对依赖已排除 Rust/CI 脚本的用例（`source-lints` Rust 规则、`cli/{lint,format,check,bake}`）显式归类 `FROZEN` 避免无效消耗。
14. **2026-12-02 19:55 3h 审计固化（PCH 清理防假错 + 内测特性 Release 速测 + 禁重复扫绿）**：
    - **(a) Builtin/头文件变更必清 PCH**：改动 `BunBuiltinNames.h`、`src/js/builtins/*` 导出或 C++ 类绑定头文件后，构建前先 `rm -f build/release/pch/root-pch.h.hxx.pch`，防止陈旧 PCH 引发假编译错或运行时偏移错位。
    - **(b) 内测特性与大套件分片速测**：非 ASAN 的 `bun:internal-for-testing` 逻辑可先用 `BUN_GARBAGE_COLLECTOR_LEVEL=1 BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1 ./build/release/bun test` 极速验证；对 >180s 的超重全量文件（`fetch.test.ts`、`node-http.test.ts`、`serve.test.ts`）用 `-t "..."` 或 `timeout -k 5 300` 分组验真，避免盲等超时。
    - **(c) 严禁重复扫测已登记目录**：派发只读分析子智能体前先对照 `test/stats.md` 已绿清单过滤路径，杜绝重复扫测已知全绿文件浪费 Token。
15. **2026-12-06 防内存爆仓与进程失控固化铁律（cgroup 隔离 + 串行 + `--max-concurrency=2`）**：
    - **(a) 重型/spawn 目录严禁外层并发**：`test/cli/install/`、`test/integration/`、`test/bake/`、`test/bundler/` 等会启动子进程或本地服务的测试，**严禁**使用 `ThreadPoolExecutor` / `xargs -P` 并发扫测，必须串行执行并传入 `--max-concurrency=2`（或 `1`）限制单文件内 `it.concurrent` 并发。
    - **(b) `scripts/runner.node.mjs` 限流与 `--parallel` 禁令**：跑测试禁止无上限使用 `--parallel`；必须带 `BUN_TEST_MAX_PARALLEL=8`（已在 `scripts/runner.node.mjs:471` 封顶默认值 `8`）。
    - **(c) `systemd-run` cgroup 内存与进程硬顶**：批量扫测或高风险 `install` 测试必须包裹在 `--slice=agy.slice` 具名 scope 中执行（禁止使用 `pkill`，按实际需要调整 `timeout` 时长），结束后仅清理本次 scope，确保单次测试失控绝不拖垮整机：
      ```bash
      U=bt-$$-$RANDOM
      systemd-run --scope --slice=agy.slice --unit=$U \
        -p MemoryMax=16G -p MemorySwapMax=0 -p TasksMax=128 \
        timeout --foreground -k 2 15m <测试命令>
      systemctl stop $U.scope 2>/dev/null || true   # 只清理这次测试派生的进程，不碰其他 agent
      ```
16. **2026-12-07 Debug/Release 分场合提速铁律（编译快 vs 运行快各司其职）**：
    - **(a) 平时单点/小批修复优先用 Debug 版（编译快、运行慢）**：日常定位崩溃（获取精确栈回溯）、修改少数 `.cp`/`.cpp`/`.ts` 后的单测复核与小范围迭代，**优先使用 `bun bd`（`./build/debug/bun-debug`）** 加速增量编译链接，严禁每改 1~2 个文件就触发耗时的 `bun run build:release`。
    - **(b) 仅在必要场合使用 Release 版（编译慢、运行快）**：只有在**大批量扫绿清库**、**重循环/高并发/GC/超时类性能测试**，或**攒批合并 10~15+ 个已验证修复准备阶段性全量收割**时，才执行一次 `bun run build:release` 并用 `./build/release/bun` 高速扫测。
17. **2026-12-13 3h 审计固化（攒批编译零碰撞 + `edit_file` 唯一锚点 + 临时目录隔离）**：
    - **(a) 只读子智能体禁跑 `bun bd`/`bun-debug test` 避免二进制踩踏**：只读调研子智能体严禁执行 `bun bd` 或长耗时 `bun-debug test`，防止与主智能体构建或验证任务发生可执行文件覆盖竞争（`ENOENT (deleted)`）；主智能体攒批完成多个 `.cp`/`.cpp` 修改并一次性通过 `for f in ...; do cpc --lib && zig ast-check; done` 校验后再触发单次 `bun bd`。
    - **(b) `edit_file` 必须包含唯一上下文锚点**：修改高频片段（如 `NAPI_PREAMBLE(env);`、`_.running = false;`、`if (entry.kind != .file) continue;`）时，必须在 `Target` 中包含函数签名或前后唯一上下文行，防止全局多处误替换导致隐蔽回归或返工。
    - **(c) 测试临时目录与环境变量显式隔离**：执行 `resolve.test.ts` 等依赖无上级 `node_modules` 的测试时，显式传入 `BUN_TMPDIR=/tmp TMPDIR=/tmp` 脱离仓库根目录 `/data/dev/bun/node_modules`；`bun bd` 不得包裹在 `-p TasksMax=128` 限流内（Zig LLVM 96 线程会触发 `error: SystemResources`），`TasksMax=128` 仅用于重型测试 `systemd-run`。
18. **2026-12-25 上游 Rust Bun 长期吸收规则 + 多版本 `stats.db` + Safe CP `--strict-raii` 固化**：
    - **(a) 物理隔离拉取与分波吸收**：所有上游 Rust Bun 拉取与 `checkout` 仅在独立 worktree `../bun-ref` 执行（严禁在 `/data/dev/bun` `merge`/`rebase`）；同步按 Wave 0（`vendor/`、`patches/`、`packages/bun-*`、C++/TS 胶水层与 WebKit 边界预检标 `FROZEN_WEBKIT`）→ Wave 1（基础层）→ Wave 2（运行时与工具链）推进；同步完成后整理纯能力模块清单通过 `/root/.agy/comm/task_queue.py submit` 反哺 `cp_agy` 生态标准库。
    - **(b) 多版本测试单一事实源 `test/stats.db`**：所有版本测试结果统一记录在 SQLite `test/stats.db`（`versions` / `test_files` / `test_cases`），通过 `python3 scripts/stats_db.py` 完成新版本增量建账（`seed-version`）、执行入库（`run`/`record`）、跨版本回归对比（`diff`）与 `test/stats.md` 自动生成（`report`）；`scripts/upstream_sync.py sync-tests` 已永久 `--exclude=stats.md --exclude=stats.db* --exclude=stats_v*.md`。
    - **(c) Safe CP `--strict-raii` 门禁（`syntax-20261221-safe-cp-strict-raii`）**：新增与重构的 `.cp` 模块优先采用 CP 原生 RAII（`OwnedBytes`/`OwnedStr`/`ManagedVec<T>`/`~init()`/`@arena`），使用 `/data/dev/cp/cap/bin/cpc brief --strict-raii` 校验 `raw_alloc=0, zig_unmanaged=0`；底层内存原语隔离在 `unsafe {}` 内并对外封装 `~init()`。
    - **(d) 反哺 `cp_agy` 顺序铁律 & 新 `cpc` 避坑固化**：所有 1.5+ 新增通用能力必须先在 `capbun` 通过完整测试后再提单沉淀至 CP 生态；提交 `test/stats.db` 前先执行 `PRAGMA wal_checkpoint(TRUNCATE)` 避免 WAL 残留；`cpc` 语法避坑：`from` 为保留字（参数勿命名 `from`）、`if (comptime ...)` 内访问 `field.name` 先提前绑定 `const fname = field.name;`（已提单 `task-bun-20261225-comptime-field-name`）、只读 `union(enum)` 方法省去 `*_` 接收者、禁止 `for (item, i of ...)` 双变量遍历（改用外部 `let i: usize = 0;`）。
19. **2026-12-25 用户确立 Rust→CP 1.5.0 自底向上严格迁移铁律（必须 100% 遵守）**：
    - **(a) 自底向上按依赖拓扑迁移**：按依赖层级从最底层基础库（`bun_alloc`/`ptr`/`threading`/`paths`/`collections`/`bun_core`/`sys`/`io`/`http_types`/`http1`/`hpack`/`deflate`/`zlib`/`zstd`/`brotli`/`tar`/`zip`/`archive`/`dns`/`websocket`/`png`/`jpeg`/`webp`/`histogram`/`sort`/`exe_format`）逐层向上推进至 `http`/`sql`/`js_parser`/`css`/`bundler`/`resolver`/`install`/`jsc`/`runtime`/`cli`，严禁跨层跳着迁。
    - **(b) Rust 所有权与借用规则 100% 迁移，严禁偷工减料**：Rust 的所有权（`move`/`own`/`~init()`/`drop`）、只读/独占可变借用（`_`/`v: T` vs `*_`/`v: *T`）与生命周期约束必须完整迁移到 Safe CP（强制 `cpc brief --strict-raii` `raw_alloc=0, zig_unmanaged=0`）。
    - **(c) 双向 ±20% 行数对标红线（`0.80x <= CP / RS <= 1.20x`）**：每个修改或新增的 `.cp` 文件必须与上游对应 `.rs` 文件对比行数，既不得膨胀超过 `+20%`（`> 1.20x`），也不得缩水超过 `-20%`（`< 0.80x`，防偷工减料）；凡超出该区间者，必须在汇报表格中**详细说明原因**。
    - **(d) 每 10 个文件作为一个阶段性里程碑**：每完成 10 个 `.cp` 文件的迁移/修改，必须：① 输出 10 文件对比表格（CP 文件、对应 RS 文件、RS 行数、CP 行数、比例、是否达标、超标原因、门禁状态）；② 向用户汇报一次；③ 更新 `SESSION.md`/`CHANGELOG.md`/`DEVLOG.md`；④ 执行一次原子 `git commit && git push`。
    - **(e) 迁移与测试解耦**：吸收迁移阶段优先保证高吞吐迁移进度（单文件 `cpc brief --strict-raii` + 阶段 `bun run zig:check`），不因频繁 `bun bd` / 单测打断迁移；测试统一后置，或单独开一路并行测试子智能体不耽搁迁移。
    - **(f) 双向文件映射、源码头来源标记与 CP 生态分级（2026-12-25 补充铁律）**：
      1. 每个新建或更新同步的 `.cp` 文件顶部第 1 行**必须**标注上游来源与 CP 生态可迁移性标签：`// Source: bun-v1.5.0 <relative/path/in/bun-ref.rs> | Eco: standalone|decouple|bun-only`（`standalone` = 零 JSC 耦合可直接沉入 CP 生态；`decouple` = 剥离少量 Bun 包装后可迁；`bun-only` = 紧耦 JSC/Bun 仅留 `capbun`）；
      2. 每完成 1 批（10 文件），汇报表格与 `MODULE_MAP.md` 同步包含**「类型（新增/修改）」**与**「CP 生态适配」**两列；
    - **(g) `vendor/` C 依赖三档策略（用户已拍板）**：
      1. **保留成熟 `vendor/` C 库（不重写 CP、不引入 Rust 构建链）**：`icu`/`zstd`/`malloc`/`webp`/`brotli`/`zlib`/`zip`/`tar`/`jpeg`/`iocp`/`archive`/`deflate`/`png`（13 crate, 593 文件 / 157K LOC，仅回移植安全/功能补丁）；
      2. **精选轻量协议库迁纯 Safe CP（反哺 CP 生态）**：`histogram` (1)、`websocket` (7)、`hpack` (9)、`http1` (20) 及已完成的 `text_diff`；
      3. **延后评估**：`dns` (`vendor/cares` 已就位，待 1.5.0 全量收敛后再评估)。

---

## 十二、 Bun 1.5.0 / AOT 收敛与大规模测试提效铁律（2026-12-27 固化）

20. **2026-12-27 长时间收敛会话新增规则与省 Token 铁律（4.3 & 4.6 固化）**：
    - **(a) 低负载与严格串行测试纪律**：同时运行子智能体严格 `<= 2` 路；所有测试扫荡必须**严格串行**（1 文件/次），统一使用 `TMPDIR=/data/bun-tmp BUN_TMPDIR=/data/bun-tmp BUN_DEBUG_QUIET_LOGS=1`，子进程必须 `start_new_session=True` + 临时日志文件（**禁 PIPE**），超时用 `os.killpg(pgid, signal.SIGKILL)` 清理进程组；严禁并发 `bun test` 洪峰，严禁盲目 `pkill`。
    - **(b) `test/stats.db` 有效 PASS 入库红线**：只有 `status == 'PASS' && pass_count >= 1 && fail_count == 0` 才记为有效 `PASS`；`pass_count == 0 && fail_count == 0` 的空/跳过套件不计入 `PASS` 分母增量；每次提交 `test/stats.db` 前执行 `PRAGMA wal_checkpoint(TRUNCATE)`。
    - **(c) 独立验证 & 防回归回退纪律**：子智能体只做源码修改 + `cpc --lib` + `vendor/zig/zig ast-check` + 4 门禁（**不跑 `bun bd`、不碰 git、`test/stats.db` 与 `/data/dev/cp/cpc/src`**）；主智能体统一串行 `BUN_ENABLE_AOT_CODEGEN=1 bun bd`（不设超时）并复测目标用例。一旦复测发现崩溃/回归（如 `Blob.cp` 或 `type-export` 无效 Ref panic），立即定向 `git checkout -- <files>` 回退并重建，绝不强行带病提交。
    - **(d) 工作树脏文件红线**：仓内长期存在约 500+ 历史无关修改文件，**严禁**执行 `git add -A`、`git add .` 或 `git checkout -- .`，每次提交必须精确列出当波修改的 `.cp`/`.zig`/文档路径。
    - **(e) AOT 开发与验证硬规则**：
      1. 所有新 AOT opcode 与操作数布局必须先在 `build/debug/codegen/aot_schema_builtins.rs` / `aot_schema.rs` 中核对行号，严禁猜测；
      2. 所有可能抛出/调用/分支的 AOT 指令必须传 `position = 0`（禁 `NONE`）；
      3. `src/codegen/builtins/index.ts` 在 `BUN_AOT_LENIENT_MISSING=1` 下必须保留 `HostRole` 占位（`builtinTableNamedBuiltins[]` 精确 1,243 项，否则 `UndeclaredNativeCode(1242)` 越界 SIGABRT）；
      4. `src/aot/emit/ast_lower.cp` 的 `internString()` 必须走 `classifyNameClass()`（覆盖 0..12 全部 `NameClass`，含 `Index(1)`/`CanonicalNumericString(2)`/`Length(6)` 等），`emitGlobalThis()` 仅可在入口块 `cur_block == 0` 缓存以保障 SSA 支配；
      5. AOT 调试日志（`aot round-trip ok:`、`[aot] useImage verdict=`）一律收敛至 `BUN_DEBUG_AOT=1` 门控下，避免污染 `stdout`/`stderr` 断言。
    - **(f) `js_parser.Parser` / `JSSink` / `Lockfile.StringBuilder` 高频避坑**：
      1. 原生模式调用 `js_parser.Parser.parse()` 前必须初始化 `ast.ASTMemoryAllocator` 作用域并设置 `opts.macro_context = &vm.transpiler.macro_context.?`（否则首次遇 `import` 即 SIGILL panic）；
      2. `JSC::LazyClassStructure::Initializer::setConstructor` 会自动设置 `prototype.constructor`，切勿在 `initializeProperties` 中重复 `putDirect(constructor)`（会触发重复属性断言）；
      3. `Lockfile.StringBuilder` 写入前必须成对执行 `count -> allocate -> append -> clamp`；
      4. C++ 中 `getIfPropertyExists()` 未命中返回空 `JSValue()`，调 `.getObject()` 前必须写 `if (val && val.isObject())`。
    - **(g) 省 Token 提效策略**：`test/aot/` `<6KB` 轻量池在 Batch 12（最后 100 文件 `0` 新增真实 PASS、`79` TIMEOUT）后已基本耗尽，**后续禁止盲目续扫该池**；优先攻坚有明确复现/聚类根因的 `FAIL`/`TIMEOUT`/`CRASH` 或接通 `src/aot/compile.cp` 4 阶段 `load/bind/lower/link` 真实管线。

21. **2026-12-28 3 小时复盘固化（Wave 151–195 提效与避坑）**：
    - **(a) `systemd-run` 隔离与唯一 Unit**：所有 `bun-debug` 测试统一在 `systemd-run --scope --slice=agy.slice --unit=bun-<tag>-<pid>-<idx> -p MemoryMax=10G -p TasksMax=512` 下运行（`unit` 名必须含 `pid`+`idx` 防并发碰撞），`finally` 内 `systemctl stop <unit>.scope`，结束批测后清理孤儿 `bun-debug` 进程，彻底杜绝 OOM 死机。
    - **(b) 零锁分片扫盘与 `FROZEN_DEP` 解冻**：批量扫测写入独立 JSONL 分片再统一入库 `test/stats.db`（零锁冲突）；大量 `missing:<pkg>` 的 `FROZEN_DEP`（如 `filenamify`/`ws`/`source-map`/`@grpc/grpc-js`/`strip-ansi`）**已存在于 `test/node_modules/`**，跑测必须注入 `NODE_PATH=/data/dev/bun/test/node_modules`。
    - **(c) Ninja 编译期零冲突流水线**：严格「分类批修 → 单次 `bun bd` → 批量验收」；`bun bd` 编译期间（~1m06s）不修改参与构建的源码，改为并行派发 **2 路只读分析子智能体** 预定位下一波根因，实现零空闲接力。
    - **(d) 先验 diff 与快速回退**：`test_cases` 若被文件级 `error_sig` 覆盖，先跑 `-t "<name>"` 拿到真实断言 diff 再改码（避免误激活死代码或误判）；验收发现退步（如 Wave 183 `evalMode`、Wave 195 `body-ce`）立即精确 `git checkout -- <files>` 回退保基线。
    - **(e) `stats.db` 与 `1.4.5` 交叉优先序**：收敛冻结项时优先筛查 `1.4.5=PASS` 但 `1.5.0=FROZEN_*` 的高胜率子集（`FROZEN_DEP` 122、`FROZEN_UNIMPLEMENTED` 80、`FROZEN_ENV` 7、`FROZEN_WEBKIT` 3），避免在 1.5.0 全新未实现特性上空转。

22. **2026-12-28 3 小时复盘固化（Wave 196–234 提效与避坑）**：
    - **(a) 严禁 `bun bd` 与 `bun-debug` 测试并发**：两者并发会触发 `GeneratedJS2Native.h` 与重新生成的 `build/debug/js` 版本错配，导致整批测试假失败重跑。
    - **(b) `CRASH` 真实首帧定位优于静态盲猜**：静态阅读易误判（如 `esbuild/css` 实为 `TIMEOUT`、`socket.zig:1228` 为 error return trace 首帧而非 panic 点）；优先用 `systemd-run` 抓 `panic(` / `Unexpected tag` 首帧（或 `-t` 隔离单条子用例 + `BUN_DEBUG_QUIET_LOGS=0`），再派只读子智能体精修。
    - **(c) 跨语言高频陷阱（C++ / JSC / HTTP3 / uWS）**：
      1. `JSString::value(globalObject)` 在新版 WebKit 返回 `GCOwnedDataScope`；用 `auto` 接收会跨调用持有 scope 触发 `!m_topGCOwnedDataScope`，必须显式写 `WTF::String`。
      2. WebKit 2025+ 头文件使用 `dynamicDowncast<T>(...)` 与 `JSC::jsString(vm, String("..."_s))`；`bun.String.static(...)` 需 `[:0]const u8`。
      3. `Http3Context.h` / `Http3App.h` 路由方法名必须统一大写（与 `HttpRouter.h` 一致）；`HttpContext.h` 对未结束 HTTP/1.0 `closeDelimited` 超时/对端 EOF 需用 `LIBUS_SOCKET_CLOSE_CODE_CONNECTION_RESET`。
      4. `vendor/` 目录被 `.gitignore` 忽略，本地补丁（如 `libjpeg-turbo`/`libwebp`）需显式登记在 `DEVLOG.md` 并从 `git add` 排除。
    - **(d) 无现成实现的模块及时止损归类**：如 `highwayStringsForTesting`（缺 21 个 SIMD 内核）、`proxyInternals`（缺 `proxy_testing.{cp,zig}`）、`Bun.serve({ http2: true })` 与 `restart-after-crash`（ASan 拦截主动 SEGV），直接归类 `FROZEN_UNIMPLEMENTED`/`FROZEN_ENV`，把火力集中在真实 bug（如本轮 **+31 PASS、`CRASH 13→5`**）。

23. **2026-12-28 3 小时复盘固化（Wave 235–285 提效与避坑）**：
    - **(a) 单核心大套件聚类爆破 ROI**：集中 2 路只读子智能体对同一大套件按失败簇并行定位、单次 `bun bd` 批量收割（`bun-serve-file` **`186/30 → 215/1`**、`node-sqlite` **`TIMEOUT 124/4 → 153/2`**，单窗口累计 **+58 PASS**），远高于零散跨目录扫盘。
    - **(b) SQLite / 生命周期 / 并发铁律**：
      1. `JSSQLStatement.cpp` 的 `SQLiteSingleton* _instance` 必须 `static thread_local`（`Bun__closeAllSQLiteDatabasesForTermination` 由各 VM 各自退出调用）；
      2. `NodeSqlite.h` `BusyScope` 必须先 `++m_busyDepth` 再 `sweepOrphaned*()`，且 `finalizeTrackedStatements`/`sweepOrphanedStatements` 用两阶段摘除 + `std::exchange(record->stmt, nullptr)` 并在 `BusyScope` 后复检 `REQUIRE_DB_OPEN`；
      3. `~JSDatabaseSync()`（GC sweep 期间 `mutatorState != Running`）严禁回调 JS authorizer（有 authorizer 时改挂纯 C `SQLITE_DENY` 回调以回滚未完成写入）；进程退出前清 `nullptr`。
    - **(c) HTTP/Server/uWS 高频陷阱**：
      1. `uws_res_prepare_for_sendfile` 写完 `\r\n` 必须置 `HTTP_WRITE_CALLED`，否则 `sendfile` 降级 `BufferedReader` 会双写 `\r\n`；
      2. `FileResponseStream.onAborted` 必须在触发 JS `on_abort`（用户可能 `closeSync(fd)`）前执行 `if (_.mode == .reader) _.reader.pause()` 以完成 Linux `EPOLL_CTL_DEL`；
      3. `doRenderHeadResponse` 转发 `.Blob` 至 `doSendfile` 必须转移所有权（`blob.* = .{}`）防 double-deref；`development: true` 404/403 须调 `defaultOnUnhandledRejection` 而非 `vm.onUnhandledRejection`（后者置 `any_unhandled = true` 污染 `exitCode = 1`）；
      4. `doRenderWithBody` `.Bytes` 分支勿在首字节前提前 `renderMetadata()`（交 `onPipe` 延迟写头），确保首字节前上游报错能进 `runErrorHandler` 返回 `500`；`FileRoute.cp` 过滤 `content-length` 时勿调 `markWroteContentLengthHeader()`。
    - **(d) CP 重构与测试回归防护**：
      1. 批量替换英文文案时留意误将错误消息中的 `and`/`or` 改为 `&&`/`||`（如 `validators.cp` 与 `fs.test.ts:6716`）；
      2. `glob/matcher.cp` 中含 `{` 的普通 glob 须走零分配 `matchBrace`，避免误入 `extMatch` 引发 7.8 万次重编译与堆分配超时；
      3. `Bun.inspect` 的 `depth = Infinity` 在 `ulimit -s 65536` 下仍于 `400 < n <= 512` 触发硬编码 `StackCheck`（Debug+ASAN 下 `printAs` 单帧过大）。

24. **2026-12-28 20:00 3 小时复盘固化（Wave 336–344 提效与生命周期防护）**：
    - **(a) TIMEOUT 优先级分诊（避开 86 个 `0-fail` 墙钟超时）**：全仓 `TIMEOUT` 中 `fail_count=0` 的 86 个套件经抽样（`jsonl-parse` 4GiB、`fetch-args` 19×224MiB、`fetch-gzip` 1GiB、`fetch-keepalive`/`test-use-system-ca`/`setTimeout`/`text-decoder`/`fetch-backpressure`/`watch`/`in-process-cron` 60s 整分/`AsyncLocalStorage` 100k Map 拷贝）几乎全为 25s/35s 墙钟截断；后续默认**跳过 `0-fail` `wall_timeout`**，火力集中于 **`fail_count >= 1`（含已修待复测）与 `CRASH`**。
    - **(b) `cpc_brief.py` 与高频命令纪律**：对存量 `ratio_ok=False` 的大文件（`server.cp`/`resolver.cp`/`fetch.cp`/`InternalState.cp`），`cpc_brief.py` 编译 `PASS` 仍返回 `rc=1`，串联 `bun bd --version` 时用 `;` 确认 `PASS` 后执行而非 `&&`。
    - **(c) uWS / CP 生命周期与算法退化**：
      1. `packages/bun-uws/src/HttpContext.h` 全部用户回调后必须守卫 `isClosedOrUpgraded(s)`（防升级 WS 后沿旧 `HttpResponseData` 指针读写导致类型混淆/UAF）；
      2. `NodeHTTPResponse.cp` `upgrade()` 前须置空 `raw_response`、置 `flags.upgraded = true` 并清理 `clearAborted`/`clearOnData`/`clearOnWritable`/`clearTimeout`；`DerefGuard` 必须注册在清理 `_.raw_response` 的 `defer` **之前**（LIFO）；
      3. `for (*x of list.items)` 下 CP lowering 已解引用 `x`，调用 `append(x)` 禁写 `x.*`；`fetch.cp` `normalizeDataURLMimeType` 去重必须用 `StringHashMapUnmanaged(void)`（`ArrayList` 在 100k 参数下 `O(N²)` 超时）。

25. **2026-12-28 23:20 3 小时复盘固化（Wave 364–398 提效与 AOT 突破）**：
    - **(a) AOT 独立二进制端到端打通 4 要素**：(1) `StandaloneFlags.has_compiled_program` (bit 14)；(2) `Arguments.cp` 剥离 `"compile"` 位置参数、`--explain` 用单值 `args.option`、`cli.cp` 静态 `static fn isCompileCommand()`；(3) `BunBuiltinNames.cpp` 实现 `Bun__AOT__setNamesOfHost()` + `BunAOTCompatStubs.cpp` 注册最小 `JSC::AOT::BuiltinBindingSet`（`console.log` overload `4220`/`4221`，禁 `constinit` 含 `reinterpret_cast`）；(4) `ZigGlobalObject.h:129` `StructureFlags |= JSC::WriteHooksHonorImmutableProperties`（否则 `globalThis cannot be made immutable`）。
    - **(b) `test/aot/` 并发防 OOM**：`test/aot/harness/commands.ts` 默认按 `availableParallelism()` 并发完整可执行 AOT 构建；在 `MemoryMax=10G` 下必传 **`AOT_PROGRAMS_JOBS=1`**。
    - **(c) uWS / HTTP / IPC / StackCheck 高频根因**：
      1. `HttpResponse::hasResponded()` 实为 `!(state & HTTP_RESPONSE_PENDING)`（响应彻底结束），判断“状态行已发出”须同时检查 `!_.flags.has_written_status && !resp.state().isHttpStatusCalled()`；
      2. `uws_res_end_without_body` 须在 `!(HTTP_END_CALLED | HTTP_WRITE_CALLED)` 时先调 `uwsRes->writeMark()` 补 `Date:` 头；
      3. `RequestContext.cp` 调 `old.resolve` / `forceClose` 须外包 `_.ref()+DerefGuard` 并在 `forceClose` 前 cancel `_.byte_stream`；
      4. `ConsoleObject.cp` 将热递归分支（`writePropertyKey`/`enterCircular`/`printObjectClose`）拆为 `noinline` 可将 Debug+ASAN 512 层 `Bun.inspect` 压入栈安全线（`25/0 FULL PASS`）。
    - **(d) Glob / Symlink / 假 `FAIL` 止损**：`GlobWalker.cp` 对 symlink 目录在 `transitionToDirIterState` 做 `DirId` 环检测（勿将普通目录入 `ancestors`）；`matcher.cp` `{` 分支禁复制 `brace_state` 回溯副本；`error-code-mirror.test.ts`（引 `ErrorCode.rs`）、4 个 `bun:internal-for-testing` 缺后端套件、`v8-heap-snapshot` `StreamPipeToOperation` 与 `fs/cp.test.ts` `Stats.isFile` 猴子补丁属架构差异，直接标记跳过不空转。

26. **2026-12-29 02:18 3 小时复盘固化（Wave 399–417 提效与 `release` 加速突破）**：
    - **(a) 成批提速核心突破——`build/release/bun`（122 MB）替代 `1.38 GB` ASan `bun-debug`**：实测单套件快 **10×–21×**（`cyclic-imports-async-bundler` `5.75s→0.56s`、`bundler_promiseall_deadcode` `7.39s→0.35s`）；`BunAOTRuntime.cpp` 需显式 `#include <JavaScriptCore/InitializeThreading.h>`（Debug 靠 PCH 隐含）；`build/release/bun` 对 `test/aot/` 完全兼容（无 `isDebug`/`isASAN` 差异）。全量扫 **`TIMEOUT (281)`** 一次回收 **`185/281`（`6` 个 `FULL PASS` 含 `559` 用例、`179` 精确 `FAIL`/`CRASH`、`TIMEOUT 281→96`）**。
    - **(b) `stats.db` 驱动零重复探测**：候选 `test/aot/` 必须直接从 `test/stats.db WHERE status='FROZEN_WEBKIT'` 筛选，且批扫每项必加 `timeout <N>`，避免重复跑已 `PASS` 套件或被单测挂死拖慢。
    - **(c) AOT & 信号处理经验**：(1) `embed.cp` 启动 `Bun__AOT__useImage` 必须传入真实 ELF build-id（`readSelfIdentity()`），与 `build_command.cp` `readCarrierIdentity()` 严格对称；(2) `BUNAOTRT` `image_form` 位于 offset `26`；(3) `JSEventEmitterPrototype` 含 `IsImmutablePrototypeExoticObject`，需 C++ `setPrototypeDirect`（`jsFunctionMakeProcessInheritFrom`）而非 JS `Object.setPrototypeOf`；(4) `runner.cp` `--test-worker` 等待循环须包裹 `wait_loop.ref()`/`unref()` 防 POSIX 空转。
    - **(d) 真实瓶颈止损**：`test/cli/check/`（262 套件）中 266 个为普通 `bun check`、`compile_check.cp` 的 47 个 `Bun__Check__*` 宿主回调尚未实现；`BUN_AOT_PIPELINE=1` Stage 1–3 当前接空桩。后续优先用 `build/release/bun` 成批收割 `FAIL` 聚类与 47 个新暴露 1-fail 套件。


27. **2026-12-29 05:16 3 小时复盘固化（Wave 425–437 提效与根因防护）**：
    - **(a) 全量 `282/282` `FAIL` Release 精确基线与批修节奏**：3 个原始 `CRASH` 根因清零（`FormatStackTraceForJS.cpp` 拦截 `Proxy`/`WasmGC`、`io.cp` 可重试 `Loop.tryGet()`、`NsPropInliner` `StackCheck`），连取 `s3-connection-close`（`13/0`）、`s3-list-encode-overflow`（`62/0`）、`broadcast-channel`（`19/0`）、`fetch.stream`（`137/0`）4 个 `FULL PASS`；`node-http-with-ws` 推进 `20→14 fail`。
    - **(b) `gdb` 直击 `release` 崩溃**：对无符号 `release` 崩溃优先跑 `gdb -batch -ex "x/i $rip" -ex "info reg" -ex "bt 15"`（5 秒定位），远快于盲扫源码（已锁定 `node-http-with-ws` `0x3748ea9` 读取函数序言 `0x10ec8348e5894855`）。
    - **(c) 泄漏排查二分法（防误改）**：RSS 异常测试必须同测 `rss`/`heapUsed`/`external` 及 `await Bun.sleep(50); Bun.gc(true)`（`undici.request` `dHeap 192.06→0.033 MiB`，确认非 `fetch.cp` 泄漏而是同步微任务未让出+分配器峰值滞留）。`IncomingMessage.headers` 为只读 getter，手动构造须用 `Object.defineProperty`。
    - **(d) 新增未实现/夹具止损项**：`ModuleGraph.cpp` 缺失（阻塞 `node-sqlite` `154/1` 与 `s3-upload-abort` Test 14）、`js-sink-sourmap-fixture/index.mjs` 循环 TLA（`bun-server` `99/1`）、`StreamPipeToOperation` 缺失（`v8-heap-snapshot` `7/1`）。
    - **(e) `S3`/`ResumableSink`/`AOT` 高频缺陷**：`ResumableSink.initExactRefs` 异常分支须用 `detachJS()`（禁 `deinit()`），`drain`/`onStreamPipe` 须包 `ref()/defer deref()`；`writeLateEnd` 用 `comptime @hasDecl` 隔离 `FetchTasklet`；`MultiPartUpload` 在 `.wait_stream_check` 期间禁调 `processBuffered`；`src/aot/compile.cp` Stage 1–4 与 `ast_lower.lowerSource` 禁 `catch null`/`catch {}` 吞错。

28. **2026-12-29 3 小时复盘固化（W692–W706 提效与 AOT 规模解冻突破）**：
    - **(a) 单次 `build:release` 打包 5–8 个 1–5 fail 精准修复 + AOT 高倍率特性**：每次 `build:release`（~1m40s，产物为 `./build/release/bun`，非 `bun-release`）打包多个经 `/data/dev/bun-ref` 对齐的短平快修复（单波 +4~+8 FULL PASS），避免单点修复反复链接。
    - **(b) `systemd-run` 稳态铁律**：统一 `-p MemoryMax=6G -p TasksMax=1024`（`TasksMax=256` 会致 `test.concurrent` `pthread_create` `SIGABRT 134`）、`BUN_RUNTIME_TRANSPILER_CACHE_PATH=0`、输出重定向至临时文件（严禁直接管道接 `| tail`）、结束后 `systemctl stop "$UNIT.scope"` 并定期清理 `PPID=1` 孤儿 `bun`。
    - **(c) AOT 规模解冻管线（`test/aot/` 1,583 项）**：AOT Rocket #1（W703 闭捕获 + `this`）与 #2（W705 放行 `EXCLUDED_CODE_OUTSIDE_IMAGE` + `OPCODE_MODULE_BUILTIN`/`import.meta.*`/`require.cache` + TS `as`/`!` 剥离 + 可变闭包装箱）后，按 `length(path) > 35` 优先批扫描述性单测（1–2s/个），3 路并行零编译收割（单批 120 套件出 10–12+ FULL PASS，远高于短名大集成套件）。
    - **(d) 高频根因速查**：`PrehashedCaseInsensitive.hash` 调用 `map.getAdapted` 须传 `prehashed.input` 防 44MB 解析器泄漏；`ParseTask.cp` `source_ptr == null` 路径须释放 `user_context` 并关闭 `original_source_fd`；`http.cp` `holdsOffReceiving()` 须返回 `hasPendingCompressed() || isReceivePaused()`；`StandaloneModuleGraph.cp` `cleanupTempFile` 须 `unlinkat(temp_dir_fd)` 且 `ELF.getData()` 须校验 `AT_PHDR`/`PT_LOAD` 与 `MADV_POPULATE_READ`；`extern "C"` 声明禁放函数体内。

29. **2027-01-02 日常快速测试构建配置固化（`build/debug-fast`）**：
    - **(a) 轻量 Debug 构建（日常修 Bug / 跑功能测试首选）**：
      - Profile：`debug-fast`（产物 `./build/debug-fast/bun-debug`，约 492 MB，较原 1.3 GB ASAN debug 缩减 62%），命令：`source ./env.sh && bun run build:debug-fast`（或 `bun run bdf`）。
      - 配置参数：`-Doptimize=Debug -Denable_asan=false -Denable_logs=false -Dllvm_codegen_threads=96 -Dcodegen_embed=false`，配合 `BUN_BUILD_FAST=1`（Zig `strip=true`）与 `BUN_ENABLE_AOT_CODEGEN=1`；C++ 使用 `-g0`，`ld.lld` 精简为 `-Wl,-O0 -Wl,--strip-debug`（移除 `--compress-debug-sections=zlib`、`--gdb-index`、`-Wl,-O2`、`--sort-section=name`、`--icf=safe`、`-Map`）。
      - 实测对比（单 `.cp` 改动增量重编）：旧 `build/release` Zig 编译 ~80s + 链接总计 ~107s；新 `build/debug-fast` Zig 编译仅 **27s**（~3x 提速），空载/低负载链接 ~15–20s（总计 ~45s；高磁盘 I/O 并发下约 80s）。
    - **(b) 分层迭代纪律**：
      1. 改 `.cp` 后先用 `/data/dev/cp/cap/bin/cpc check` / `cpc --lib <f.cp> -o <f.zig> && vendor/zig/zig ast-check <f.zig>` 秒级排错（~20ms）；
      2. 同类修复批量改完后编 1 次 `debug-fast` 集中验证（注意 Debug 模式下大套件耗时较 Release 慢，超时适当放宽至 60–150s）；
      3. 阶段收口、封板或跑重型大套件/性能基准时，再编 1 次 `build/release`；
      4. `env.sh` 已固化 `AOT_ENGINE_DIRECTORY` 与 `BUN_ENABLE_AOT_CODEGEN=1`，并支持 5 路短生命周期子智能体并行推进。
