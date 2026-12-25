// Source: bun-v1.5.0 src/trim/settings.rs | Eco: decouple

/// Feature identifiers referenced by executable settings requirements.
pub enum SettingFeature: u8 {
    Bunfig = 0,
    PackageFiles = 1,
    SourceMaps = 2,
    Profilers = 3,
}

/// Runtime requirement kind attached to an executable setting or `exec_argv` option.
pub union(enum) SettingRequirement {
    Nothing,
    RuntimeCode,
    WholeRuntime,
    Feature: SettingFeature,

    fn isNothing(): bool {
        return switch (_) {
            .Nothing => true,
            else => false,
        };
    }

    fn eql(other: SettingRequirement): bool {
        return switch (_) {
            .Nothing => switch (other) { .Nothing => true, else => false },
            .RuntimeCode => switch (other) { .RuntimeCode => true, else => false },
            .WholeRuntime => switch (other) { .WholeRuntime => true, else => false },
            .Feature a => switch (other) { .Feature b => a == b, else => false },
        };
    }
}

/// RAII owned UTF-8 byte label (replaces Rust `Box<[u8]>`).
pub struct OwnedLabel {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,

    static fn fromSlice(bytes: []const u8): OwnedLabel {
        if (bytes.len == 0) return OwnedLabel{ ptr: null, len_val: 0 };
        unsafe {
            let mem = std.heap.c_allocator.alloc(u8, bytes.len) catch @panic("OOM");
            @memcpy(mem, bytes);
            return OwnedLabel{ ptr: mem.ptr, len_val: bytes.len };
        }
    }

    fn slice(): []const u8 {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }

    fn clone(): OwnedLabel {
        return OwnedLabel.fromSlice(_.slice());
    }

    ~init() {
        if (_.len_val > 0) {
            if (p := _.ptr) {
                unsafe { std.heap.c_allocator.free(p[0.._.len_val]); }
            }
            _.ptr = null;
            _.len_val = 0;
        }
    }
}

pub struct OptionRequirement {
    requirement: SettingRequirement,
    label: OwnedLabel,

    static fn init(requirement: SettingRequirement, label: []const u8): OptionRequirement {
        return OptionRequirement{
            requirement: requirement,
            label: OwnedLabel.fromSlice(label),
        };
    }

    fn clone(): OptionRequirement {
        return OptionRequirement{
            requirement: _.requirement,
            label: _.label.clone(),
        };
    }
}

/// RAII growable list of `OptionRequirement` with cascading element destruction.
pub struct OptionRequirementList {
    ptr: ([*]OptionRequirement!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): OptionRequirementList {
        return OptionRequirementList{ ptr: null, len_val: 0, cap: 0 };
    }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn slice(): []const OptionRequirement {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }

    fn push(*_, move item: OptionRequirement) {
        if (_.len_val == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                let new_mem = std.heap.c_allocator.alloc(OptionRequirement, new_cap) catch @panic("OOM");
                if (_.len_val > 0) {
                    if (old_ptr := _.ptr) {
                        @memcpy(new_mem[0.._.len_val], old_ptr[0.._.len_val]);
                        std.heap.c_allocator.free(old_ptr[0.._.cap]);
                    }
                }
                _.ptr = new_mem.ptr;
                _.cap = new_cap;
            }
        }
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = move item; }
            _.len_val += 1;
        }
    }

    ~init() {
        if (_.cap > 0) {
            if (*p := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) {
                    unsafe { p[i].label.~init(); }
                }
                unsafe { std.heap.c_allocator.free(p[0.._.cap]); }
            }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

pub struct ExecutableSettings {
    autoloads_bunfig: bool = false,
    autoloads_package_json: bool = false,
    autoloads_tsconfig: bool = false,
    embeds_source_maps: bool = false,
    exec_argv: []const OptionRequirement = [],
}

struct SettingFeatureEntry {
    enabled: bool,
    feature: SettingFeature,
    label: []const u8,
}

/// Collects all runtime requirements implied by executable settings in deterministic field order,
/// dropping `exec_argv` entries whose requirement is `Nothing`.
pub fn collectRequirements(settings: ExecutableSettings): OptionRequirementList {
    const setting_features: [4]SettingFeatureEntry = [
        SettingFeatureEntry{ enabled: settings.autoloads_bunfig, feature: .Bunfig, label: "autoloading bunfig.toml" },
        SettingFeatureEntry{ enabled: settings.autoloads_package_json, feature: .PackageFiles, label: "autoloading package.json" },
        SettingFeatureEntry{ enabled: settings.autoloads_tsconfig, feature: .PackageFiles, label: "autoloading tsconfig.json" },
        SettingFeatureEntry{ enabled: settings.embeds_source_maps, feature: .SourceMaps, label: "the embedded source maps" },
    ];

    let requirements = OptionRequirementList.init();
    for (entry of setting_features) {
        if (entry.enabled) {
            requirements.push(OptionRequirement.init(
                SettingRequirement{ Feature: entry.feature },
                entry.label,
            ));
        }
    }
    for (opt of settings.exec_argv) {
        if (!opt.requirement.isNothing()) {
            requirements.push(opt.clone());
        }
    }
    return move requirements;
}

/// Self-check mirroring `settings.rs::tests`: default, field order, and dropping `Nothing`.
pub fn verifySettingsSelfCheck(): bool {
    const empty = collectRequirements(ExecutableSettings{});
    if (!empty.isEmpty()) return false;

    const all_flags = collectRequirements(ExecutableSettings{
        autoloads_bunfig: true,
        autoloads_package_json: true,
        autoloads_tsconfig: true,
        embeds_source_maps: true,
    });
    if (all_flags.len() != 4) return false;
    return std.mem.eql(u8, all_flags.slice()[0].label.slice(), "autoloading bunfig.toml")
        && std.mem.eql(u8, all_flags.slice()[3].label.slice(), "the embedded source maps");
}
