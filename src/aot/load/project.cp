// Source: bun-v1.5.0 src/aot/load/project.rs | Eco: standalone

pub struct FileId {
    raw: u32 = 0,
    fn eql(other: FileId): bool { return _.raw == other.raw; }
    fn order(other: FileId): std.math.Order { return std.math.order(_.raw, other.raw); }
}

pub enum ProjectId: u8 {
    Application = 0,
    Runtime = 1,

    const COUNT: usize = 2;
    const ALL: [2]ProjectId = [ .Application, .Runtime ];

    fn index(): usize { return usize(@intFromEnum(_)); }
    fn eql(other: ProjectId): bool { return @intFromEnum(_) == @intFromEnum(other); }
    fn order(other: ProjectId): std.math.Order {
        return std.math.order(@intFromEnum(_), @intFromEnum(other));
    }
}

pub struct ProgramFile {
    project: ProjectId,
    file: FileId,

    fn eql(other: ProgramFile): bool {
        return _.project.eql(other.project) && _.file.eql(other.file);
    }

    fn order(other: ProgramFile): std.math.Order {
        const proj_ord = _.project.order(other.project);
        if (proj_ord != .eq) return proj_ord;
        return _.file.order(other.file);
    }

    fn less_than(other: ProgramFile): bool {
        return _.order(other) == .lt;
    }
}

pub fn PerProjectEntry(comptime T: type): type {
    return struct {
        project: ProjectId,
        value: *const T,
    };
}

pub fn PerProject(comptime T: type): type {
    return struct {
        application: T,
        runtime: T,

        fn get(project: ProjectId): *const T {
            return switch (project) {
                .Application => &_.application,
                .Runtime => &_.runtime,
            };
        }

        fn get_mut(*_, project: ProjectId): *T {
            return switch (project) {
                .Application => &_.application,
                .Runtime => &_.runtime,
            };
        }

        fn as_ref(): PerProject(*const T) {
            return PerProject(*const T){
                application: &_.application,
                runtime: &_.runtime,
            };
        }

        fn map(comptime U: type, convert: *const fn (ProjectId, T): U): PerProject(U) {
            return PerProject(U){
                application: convert(.Application, _.application),
                runtime: convert(.Runtime, _.runtime),
            };
        }

        fn iter(): [2]PerProjectEntry(T) {
            const entries: [2]PerProjectEntry(T) = [
                PerProjectEntry(T){ project: .Application, value: &_.application },
                PerProjectEntry(T){ project: .Runtime, value: &_.runtime },
            ];
            return entries;
        }
    };
}
