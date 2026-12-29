// Source: bun-v1.5.0 src/install/repository.rs | Eco: bun-only
struct DeinitGuard<T> {
    ptr: *T,
    ~init() {
        _.ptr.deinit();
    }
}

struct FreeGuard<T> {
    alloc: std.mem.Allocator,
    slice: []const T,
    ~init() {
        unsafe { _.alloc.free(_.slice); }
    }
}

struct CloseGuard<T> {
    handle: T,
    ~init() {
        _.handle.close();
    }
}

const tl_bufs = bun.ThreadlocalBuffers(struct {
    final_path_buf: bun.PathBuffer = undefined,
    ssh_path_buf: bun.PathBuffer = undefined,
    folder_name_buf: bun.PathBuffer = undefined,
    json_path_buf: bun.PathBuffer = undefined,
});

let sloppy_holder: SloppyGlobalGitConfig = {};
let sloppy_load_and_parse_once = std.once(SloppyGlobalGitConfig.loadAndParse);

struct SloppyGlobalGitConfig {
    has_askpass: bool = false,
    has_ssh_command: bool = false,

    static fn get(): SloppyGlobalGitConfig {
        sloppy_load_and_parse_once.call();
        return sloppy_holder;
    }

    static fn loadAndParse() {
        const home_dir = bun.env_var.HOME.get() ?? "";
        if (home_dir.len == 0) return;

        let config_file_path_buf: bun.PathBuffer = undefined;
        const cfg_parts: [1]string = [ ".gitconfig" ];
        const config_file_path = bun.path.joinAbsStringBufZ(home_dir, &config_file_path_buf, &cfg_parts, .auto);
        let stack_fallback = std.heap.stackFallback(4096, bun.default_allocator);
        const allocator = stack_fallback.get();
        const source = File.toSource(config_file_path, allocator, { convert_bom: true }).unwrap() catch {
            return;
        };
        const _source_guard = FreeGuard<u8>{ alloc: allocator, slice: source.contents };

        let remaining = bun.strings.split(source.contents, "\n");
        let found_askpass = false;
        let found_ssh_command = false;
        let in_core_section = false;
        while (line_ := remaining.next()) {
            if (found_askpass && found_ssh_command) break;

            const line = strings.trim(line_, "\t \r");

            if (line.len == 0) continue;
            // skip comments
            if (line[0] == '#') continue;

            if (line[0] == '[') {
                if (end_bracket := strings.indexOfChar(line, ']')) {
                    if (strings.eqlComptime(line[0 .. end_bracket + 1], "[core]")) {
                        in_core_section = true;
                        continue;
                    }
                }
                in_core_section = false;
                continue;
            }

            if (in_core_section) {
                if (!found_askpass) {
                    if (line.len > "askpass".len && strings.eqlCaseInsensitiveASCIIIgnoreLength(line[0.."askpass".len], "askpass") && switch (line["askpass".len]) {
                        ' ', '\t', '=' => true,
                        else => false,
                    }) {
                        found_askpass = true;
                        continue;
                    }
                }

                if (!found_ssh_command) {
                    if (line.len > "sshCommand".len && strings.eqlCaseInsensitiveASCIIIgnoreLength(line[0.."sshCommand".len], "sshCommand") && switch (line["sshCommand".len]) {
                        ' ', '\t', '=' => true,
                        else => false,
                    }) {
                        found_ssh_command = true;
                    }
                }
            } else {
                if (!found_askpass) {
                    if (line.len > "core.askpass".len && strings.eqlCaseInsensitiveASCIIIgnoreLength(line[0.."core.askpass".len], "core.askpass") && switch (line["core.askpass".len]) {
                        ' ', '\t', '=' => true,
                        else => false,
                    }) {
                        found_askpass = true;
                        continue;
                    }
                }

                if (!found_ssh_command) {
                    if (line.len > "core.sshCommand".len && strings.eqlCaseInsensitiveASCIIIgnoreLength(line[0.."core.sshCommand".len], "core.sshCommand") && switch (line["core.sshCommand".len]) {
                        ' ', '\t', '=' => true,
                        else => false,
                    }) {
                        found_ssh_command = true;
                    }
                }
            }
        }

        sloppy_holder = {
            has_askpass: found_askpass,
            has_ssh_command: found_ssh_command,
        };
    }
}

pub struct SharedEnv {
    env: DotEnv.Map? = null,
    pub fn get(*_, allocator: std.mem.Allocator, other: *DotEnv.Loader): DotEnv.Map {
        return _.env ?? brk: {
            // Note: currently if the user sets this to some value that causes
            // a prompt for a password, the stdout of the prompt will be masked
            // by further output of the rest of the install process.
            // A value can still be entered, but we need to find a workaround
            // so the user can see what is being prompted. By default the settings
            // below will cause no prompt and throw instead.
            let cloned = bun.handleOom(other.map.cloneWithAllocator(allocator));

            if (cloned.get("GIT_ASKPASS") == null) {
                const config = SloppyGlobalGitConfig.get();
                if (!config.has_askpass) {
                    bun.handleOom(cloned.put("GIT_ASKPASS", "echo"));
                }
            }

            if (cloned.get("GIT_SSH_COMMAND") == null) {
                const config = SloppyGlobalGitConfig.get();
                if (!config.has_ssh_command) {
                    bun.handleOom(cloned.put("GIT_SSH_COMMAND", "ssh -oStrictHostKeyChecking=accept-new"));
                }
            }

            _.env = cloned;
            break :brk _.env.?;
        };
    }
}


pub struct TopStorePathFormatter {
    repo: Repository,
    label: string,
    string_buf: string,

    pub fn format(writer: *std.Io.Writer): std.Io.Writer.Error!void {
        writer.print("{f}", .{ Install.fmtStorePath(_.label) })?;

        if (!_.repo.owner.isEmpty()) {
            writer.print("{f}", .{ _.repo.owner.fmtStorePath(_.string_buf) })?;
            writer.writeByte('+')?;
        } else if (Dependency.isSCPLikePath(String.slice(&_.repo.repo, _.string_buf))) {
            writer.writeAll("ssh++")?;
        }

        writer.print("{f}", .{ _.repo.repo.fmtStorePath(_.string_buf) })?;

        if (!_.repo.resolved.isEmpty()) {
            writer.writeByte('+')?;
            let resolved = String.slice(&_.repo.resolved, _.string_buf);
            if (i := strings.lastIndexOfChar(resolved, '-')) {
                resolved = resolved[i + 1 ..];
            }
            writer.print("{f}", .{ Install.fmtStorePath(resolved) })?;
        } else if (!_.repo.committish.isEmpty()) {
            writer.writeByte('+')?;
            writer.print("{f}", .{ _.repo.committish.fmtStorePath(_.string_buf) })?;
        }
    }
}

pub struct TopFormatter {
    label: []const u8 = "",
    buf: []const u8,
    repository: Repository,

    pub fn format(writer: *std.Io.Writer): std.Io.Writer.Error!void {
        if (comptime Environment.allow_assert) bun.assert(_.label.len > 0);
        writer.writeAll(_.label)?;

        const sliceFn = @TypeOf(_.repository.repo).slice;
        const repo = sliceFn(&_.repository.repo, _.buf);
        if (!_.repository.owner.isEmpty()) {
            writer.writeAll(sliceFn(&_.repository.owner, _.buf))?;
            writer.writeAll("/")?;
        } else if (Dependency.isSCPLikePath(repo)) {
            writer.writeAll("ssh://")?;
        }
        writer.writeAll(repo)?;

        if (!_.repository.resolved.isEmpty()) {
            writer.writeAll("#")?;
            const resolvedSliceFn = @TypeOf(_.repository.resolved).slice;
            let resolved = resolvedSliceFn(&_.repository.resolved, _.buf);
            if (i := strings.lastIndexOfChar(resolved, '-')) {
                resolved = resolved[i + 1 ..];
            }
            writer.writeAll(resolved)?;
        } else if (!_.repository.committish.isEmpty()) {
            writer.writeAll("#")?;
            const committish_slice_fn = String.slice;
            writer.writeAll(committish_slice_fn(&_.repository.committish, _.buf))?;
        }
    }
}

@c pub struct Repository {
    static let shared_env: SharedEnv = {};
    owner: String = {},
    repo: String = {},
    committish: String = {},
    resolved: String = {},
    package_name: String = {},

    pub const Hosts = bun.ComptimeStringMap(string, .{
        .{ "bitbucket", ".org" },
        .{ "github", ".com" },
        .{ "gitlab", ".com" },
    });

    pub static fn parseAppendGit(input: string, buf: *String.Buf): OOM!Repository {
        let remain = input;
        if (strings.hasPrefixComptime(remain, "git+")) {
            remain = remain["git+".len..];
        }
        if (hash := strings.lastIndexOfChar(remain, '#')) {
            return {
                repo: buf.append(remain[0..hash])?,
                committish: buf.append(remain[hash + 1 ..])?,
            };
        }
        return {
            repo: buf.append(remain)?,
        };
    }

    pub static fn parseAppendGithub(input: string, buf: *String.Buf): OOM!Repository {
        let remain = input;
        if (strings.hasPrefixComptime(remain, "github:")) {
            remain = remain["github:".len..];
        }
        let hash: usize = 0;
        let slash: usize = 0;
        let i: usize = 0;
        while (i < remain.len) : (i += 1) {
            const c = remain[i];
            switch (c) {
                '/' => {
                    if (slash == 0) {
                        slash = i;
                    }
                },
                '#' => {
                    hash = i;
                    break;
                },
                else => {},
            }
        }

        const repo = if (hash == 0) remain[slash + 1 ..] else remain[slash + 1 .. hash];

        let result: Repository = {
            owner: buf.append(remain[0..slash])?,
            repo: buf.append(repo)?,
        };

        if (hash != 0) {
            result.committish = buf.append(remain[hash + 1 ..])?;
        }

        return result;
    }

    pub static fn createDependencyNameFromVersionLiteral(
        allocator: std.mem.Allocator,
        repository: *const Repository,
        lockfile: *Install.Lockfile,
        dep_id: Install.DependencyID,
    ): []u8 {
        const buf = lockfile.buffers.string_bytes.items;
        const dep = lockfile.buffers.dependencies.items[dep_id];
        const repo_name = repository.repo;
        const repo_name_str = lockfile.str(&repo_name);

        const name = brk: {
            let remain = repo_name_str;

            if (hash_index := strings.indexOfChar(remain, '#')) {
                remain = remain[0..hash_index];
            }

            if (remain.len == 0) break :brk remain;

            if (slash_index := strings.lastIndexOfChar(remain, '/')) {
                remain = remain[slash_index + 1 ..];
            }

            break :brk remain;
        };

        if (name.len == 0) {
            const version_literal = dep.version.literal.slice(buf);
            const name_buf = bun.handleOom(unsafe { allocator.alloc(u8, bun.sha.EVP.SHA1.digest) });
            let sha1 = bun.sha.SHA1.init();
            const _sha1_guard = DeinitGuard<@TypeOf(sha1)>{ ptr: &sha1 };
            sha1.update(version_literal);
            sha1.final(name_buf[0..bun.sha.SHA1.digest]);
            return name_buf[0..bun.sha.SHA1.digest];
        }

        return bun.handleOom(unsafe { allocator.dupe(u8, name) });
    }

    pub static fn order(lhs: *const Repository, rhs: *const Repository, lhs_buf: []const u8, rhs_buf: []const u8): std.math.Order {
        const owner_order = lhs.owner.order(&rhs.owner, lhs_buf, rhs_buf);
        if (owner_order != .eq) return owner_order;
        const repo_order = lhs.repo.order(&rhs.repo, lhs_buf, rhs_buf);
        if (repo_order != .eq) return repo_order;

        const committish_order = lhs.committish.order(&rhs.committish, lhs_buf, rhs_buf);
        if (committish_order != .eq) return committish_order;
        // Unconditional so the order stays transitive; an empty `resolved` is
        // an ordinary value here, not a wildcard like in `eql`.
        return lhs.resolved.order(&rhs.resolved, lhs_buf, rhs_buf);
    }

    pub fn count(buf: []const u8, comptime StringBuilder: type, builder: StringBuilder) {
        const slice_fn = String.slice;
        builder.count(slice_fn(&_.owner, buf));
        builder.count(slice_fn(&_.repo, buf));
        builder.count(slice_fn(&_.committish, buf));
        builder.count(slice_fn(&_.resolved, buf));
        builder.count(slice_fn(&_.package_name, buf));
    }

    pub fn clone(buf: []const u8, comptime StringBuilder: type, builder: StringBuilder): Repository {
        const slice_fn = String.slice;
        const owner = _.owner;
        const repo = _.repo;
        const committish = _.committish;
        const resolved = _.resolved;
        const package_name = _.package_name;
        return {
            owner: builder.append(String, slice_fn(&owner, buf)),
            repo: builder.append(String, slice_fn(&repo, buf)),
            committish: builder.append(String, slice_fn(&committish, buf)),
            resolved: builder.append(String, slice_fn(&resolved, buf)),
            package_name: builder.append(String, slice_fn(&package_name, buf)),
        };
    }

    pub static fn eql(lhs: *const Repository, rhs: *const Repository, lhs_buf: []const u8, rhs_buf: []const u8): bool {
        if (!lhs.owner.eql(rhs.owner, lhs_buf, rhs_buf)) return false;
        if (!lhs.repo.eql(rhs.repo, lhs_buf, rhs_buf)) return false;
        if (lhs.resolved.isEmpty() || rhs.resolved.isEmpty()) return lhs.committish.eql(rhs.committish, lhs_buf, rhs_buf);
        return lhs.resolved.eql(rhs.resolved, lhs_buf, rhs_buf);
    }

    pub fn formatAs(label: string, buf: []const u8, writer: *std.Io.Writer): std.Io.Writer.Error!void {
        const formatter = TopFormatter{ label: label, repository: _, buf: buf };
        return formatter.format(writer)?;
    }

    pub fn fmtStorePath(label: string, string_buf: string): TopStorePathFormatter {
        return {
            repo: _.*,
            label: label,
            string_buf: string_buf,
        };
    }

    pub const StorePathFormatter = TopStorePathFormatter;

    pub fn fmt(label: string, buf: []const u8): TopFormatter {
        return {
            repository: _.*,
            buf: buf,
            label: label,
        };
    }

    pub const Formatter = TopFormatter;

    static fn exec(
        allocator: std.mem.Allocator,
        _env: DotEnv.Map,
        argv: []const string,
        stderr_out: (*std.array_list.Managed(u8))?,
    ): string! {
        let env = _env;
        let std_map = env.stdEnvMap(allocator)?;
        const _std_map_guard = DeinitGuard<@TypeOf(std_map)>{ ptr: &std_map };

        const result = if (comptime Environment.isWindows)
            std.process.Child.run({
                allocator: allocator,
                argv: argv,
                env_map: std_map.get(),
            })?
        else
            std.process.Child.run({
                allocator: allocator,
                argv: argv,
                env_map: std_map.get(),
            })?;

        let keep_stdout = false;
        defer {
            if (!keep_stdout) unsafe { allocator.free(result.stdout); }
            unsafe { allocator.free(result.stderr); }
        }

        if (out := stderr_out) {
            if (result.stderr.len > 0) {
                bun.handleOom(out.appendSlice(result.stderr));
                if (result.stderr[result.stderr.len - 1] != '\n') {
                    bun.handleOom(out.append('\n'));
                }
            }
        }

        switch (result.term) {
            .Exited sig => {
                if (sig == 0) {
                    keep_stdout = true;
                    return result.stdout;
                }
                if (
                // remote: The page could not be found <-- for non git
                // remote: Repository not found. <-- for git
                // remote: fatal repository '<url>' does not exist <-- for git
                (strings.containsComptime(result.stderr, "remote:") &&
                    strings.containsComptime(result.stderr, "not") &&
                    strings.containsComptime(result.stderr, "found")) ||
                    strings.containsComptime(result.stderr, "does not exist"))
                {
                    return error.RepositoryNotFound;
                }
            },
            else => {},
        }

        return error.InstallFailed;
    }

    pub static fn trySSH(url: string): string? {
        const ssh_path_buf = &tl_bufs.get().ssh_path_buf;
        // Do not cast explicit http(s) URLs to SSH
        if (strings.hasPrefixComptime(url, "http")) {
            return null;
        }

        if (strings.hasPrefixComptime(url, "git@")) {
            return url;
        }

        if (strings.hasPrefixComptime(url, "ssh://")) {
            // TODO(markovejnovic): This is a stop-gap. One of the problems with the implementation
            // here is that we should integrate hosted_git_info more thoroughly into the codebase
            // to avoid the allocation and copy here. For now, the thread-local buffer is a good
            // enough solution to avoid having to handle init/deinit.

            // Fix malformed ssh:// URLs with colons using hosted_git_info.correctUrl
            // ssh://git@github.com:user/repo -> ssh://git@github.com/user/repo
            let pair = hosted_git_info.UrlProtocolPair{
                url: { unmanaged: url },
                protocol: { well_formed: .git_plus_ssh },
            };

            let corrected = hosted_git_info.correctUrl(&pair, bun.default_allocator) catch {
                return url; // If correction fails, return original
            };
            const _corrected_guard = DeinitGuard<@TypeOf(corrected)>{ ptr: &corrected };

            // Copy corrected URL to thread-local buffer
            const corrected_str = corrected.urlSlice();
            const result = ssh_path_buf[0..corrected_str.len];
            bun.copy(u8, result, corrected_str);
            return result;
        }

        if (Dependency.isSCPLikePath(url)) {
            bun.copy(u8, ssh_path_buf, "ssh://git@");
            let rest = ssh_path_buf["ssh://git@".len..];

            const colon_index = strings.indexOfChar(url, ':');

            if (colon := colon_index) {
                // make sure known hosts have `.com` or `.org`
                if (tld := Hosts.get(url[0..colon])) {
                    bun.copy(u8, rest, url[0..colon]);
                    bun.copy(u8, rest[colon..], tld);
                    rest[colon + tld.len] = '/';
                    bun.copy(u8, rest[colon + tld.len + 1 ..], url[colon + 1 ..]);
                    const out = ssh_path_buf[0 .. url.len + "ssh://git@".len + tld.len];
                    return out;
                }
            }

            bun.copy(u8, rest, url);
            if (colon := colon_index) rest[colon] = '/';
            const final = ssh_path_buf[0 .. url.len + "ssh://".len];
            return final;
        }

        return null;
    }

    pub static fn tryHTTPS(url: string): string? {
        const final_path_buf = &tl_bufs.get().final_path_buf;
        if (strings.hasPrefixComptime(url, "http")) {
            return url;
        }

        if (strings.hasPrefixComptime(url, "ssh://")) {
            bun.copy(u8, final_path_buf, "https");
            bun.copy(u8, final_path_buf["https".len..], url["ssh".len..]);
            const out = final_path_buf[0 .. url.len - "ssh".len + "https".len];
            return out;
        }

        if (Dependency.isSCPLikePath(url)) {
            bun.copy(u8, final_path_buf, "https://");
            let rest = final_path_buf["https://".len..];

            const colon_index = strings.indexOfChar(url, ':');

            if (colon := colon_index) {
                // make sure known hosts have `.com` or `.org`
                if (tld := Hosts.get(url[0..colon])) {
                    bun.copy(u8, rest, url[0..colon]);
                    bun.copy(u8, rest[colon..], tld);
                    rest[colon + tld.len] = '/';
                    bun.copy(u8, rest[colon + tld.len + 1 ..], url[colon + 1 ..]);
                    const out = final_path_buf[0 .. url.len + "https://".len + tld.len];
                    return out;
                }
            }

            bun.copy(u8, rest, url);
            if (colon := colon_index) rest[colon] = '/';
            return final_path_buf[0 .. url.len + "https://".len];
        }

        return null;
    }

    pub static fn download(
        allocator: std.mem.Allocator,
        env: DotEnv.Map,
        log: *logger.Log,
        cache_dir: std.fs.Dir,
        task_id: Install.Task.Id,
        name: string,
        url: string,
        attempt: u8,
        stderr_out: (*std.array_list.Managed(u8))?,
    ): std.fs.Dir! {
        bun.analytics.Features.git_dependencies += 1;
        const hex = bun.fmt.hexIntLower(task_id.get());
        const folder_name = std.fmt.bufPrintZ(&tl_bufs.get().folder_name_buf, "{f}.git", .{ hex })?;

        if (dir := cache_dir.openDirZ(folder_name, {}) catch null) {
            const path_parts: [1]string = [ folder_name ];
            const path = Path.joinAbsString(PackageManager.get().cache_directory_path, &path_parts, .auto);
            const fetch_argv: [5]string = [ "git", "-C", path, "fetch", "--quiet" ];

            * = exec(
                allocator,
                env,
                &fetch_argv,
                stderr_out,
            ) catch e => {
                log.addErrorFmt(
                    null,
                    logger.Loc.Empty,
                    allocator,
                    "\"git fetch\" for \"{f}\" failed",
                    .{ bun.fmt.forTerminal(name) },
                ) catch unreachable;
                return e;
            };
            return dir;
        } else {
            cache_dir.openDirZ(folder_name, {}) catch not_found => {
                if (not_found != error.FileNotFound) return not_found;
            };

            const target_parts: [1]string = [ folder_name ];
            const target = Path.joinAbsString(PackageManager.get().cache_directory_path, &target_parts, .auto);
            const clone_argv: [8]string = [
                "git",
                "clone",
                "-c",
                "core.longpaths=true",
                "--quiet",
                "--bare",
                url,
                target,
            ];

            * = exec(allocator, env, &clone_argv, stderr_out) catch e => {
                if (stderr_out == null && attempt > 1) {
                    log.addErrorFmt(
                        null,
                        logger.Loc.Empty,
                        allocator,
                        "\"git clone\" for \"{f}\" failed",
                        .{ bun.fmt.forTerminal(name) },
                    ) catch unreachable;
                }
                return e;
            };

            return cache_dir.openDirZ(folder_name, {})?;
        }
    }

    pub static fn findCommit(
        allocator: std.mem.Allocator,
        env: *DotEnv.Loader,
        log: *logger.Log,
        repo_dir: std.fs.Dir,
        name: string,
        committish: string,
        task_id: Install.Task.Id,
    ): string! {
        const printed = std.fmt.bufPrint(&tl_bufs.get().folder_name_buf, "{f}.git", .{ bun.fmt.hexIntLower(task_id.get()) })?;
        const path_parts: [1]string = [ printed ];
        const path = Path.joinAbsString(PackageManager.get().cache_directory_path, &path_parts, .auto);

        * = repo_dir;

        const argv_with_commit: [7]string = [ "git", "-C", path, "log", "--format=%H", "-1", committish ];
        const argv_no_commit: [6]string = [ "git", "-C", path, "log", "--format=%H", "-1" ];

        return std.mem.trim(u8, exec(
            allocator,
            Repository.shared_env.get(allocator, env),
            if (committish.len > 0) &argv_with_commit else &argv_no_commit,
            null,
        ) catch e => {
            log.addErrorFmt(
                null,
                logger.Loc.Empty,
                allocator,
                "no commit matching \"{f}\" found for \"{f}\" (but repository exists)",
                .{ bun.fmt.escapeControlChars(committish), bun.fmt.forTerminal(name) },
            ) catch unreachable;
            return e;
        }, " \t\r\n");
    }

    /// `resolved` is the `.bun-tag` value persisted to the lockfile (a commit SHA for
    /// `git`, or `<owner>-<repo>-<sha>` for `github`). It is concatenated into a cache
    /// directory name and passed to `git checkout`, so it must be a single safe path
    /// component: no separators, no NUL, and no leading `-` that git would parse as an
    /// option.
    pub static fn isSafeResolvedTag(resolved: string): bool {
        if (resolved.len == 0 || resolved.len > 256) return false;
        if (resolved[0] == '-') return false;
        if (std.mem.eql(u8, resolved, ".") || std.mem.eql(u8, resolved, "..")) return false;
        for (b of resolved) {
            const ok = (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '-' || b == '_' || b == '.';
            if (!ok) return false;
        }
        return true;
    }

    pub static fn checkout(
        allocator: std.mem.Allocator,
        env: DotEnv.Map,
        log: *logger.Log,
        cache_dir: std.fs.Dir,
        repo_dir: std.fs.Dir,
        name: string,
        url: string,
        resolved: string,
    ): ExtractData! {
        bun.analytics.Features.git_dependencies += 1;

        if (!isSafeResolvedTag(resolved)) {
            log.addErrorFmt(
                null,
                logger.Loc.Empty,
                allocator,
                "invalid git commit \"{s}\" for \"{s}\"",
                .{ resolved, name },
            ) catch unreachable;
            return error.InstallFailed;
        }

        const bufs = tl_bufs.get();
        const folder_name = PackageManager.cachedGitFolderNamePrint(&bufs.folder_name_buf, resolved, null);

        let package_dir = bun.openDir(cache_dir, folder_name) catch not_found => brk: {
            if (not_found != error.ENOENT) return not_found;

            let tmp_name_buf: [128]u8 = undefined;
            const tmp_name = FileSystem.tmpname("tmp", &tmp_name_buf, bun.fastRandom()) catch unreachable;
            const target_parts: [1]string = [ tmp_name ];
            const target = Path.joinAbsString(PackageManager.get().cache_directory_path, &target_parts, .auto);
            const fd_path = bun.getFdPath(.fromStdDir(repo_dir), &bufs.final_path_buf)?;
            const clone_argv: [8]string = [
                "git",
                "clone",
                "-c",
                "core.longpaths=true",
                "--quiet",
                "--no-checkout",
                fd_path,
                target,
            ];

            * = exec(allocator, env, &clone_argv, null) catch e => {
                cache_dir.deleteTree(tmp_name) catch {};
                log.addErrorFmt(
                    null,
                    logger.Loc.Empty,
                    allocator,
                    "\"git clone\" for \"{f}\" failed",
                    .{ bun.fmt.forTerminal(name) },
                ) catch unreachable;
                return e;
            };

            const checkout_argv: [6]string = [ "git", "-C", target, "checkout", "--quiet", resolved ];

            * = exec(allocator, env, &checkout_argv, null) catch e => {
                cache_dir.deleteTree(tmp_name) catch {};
                log.addErrorFmt(
                    null,
                    logger.Loc.Empty,
                    allocator,
                    "\"git checkout\" for \"{f}\" failed",
                    .{ bun.fmt.forTerminal(name) },
                ) catch unreachable;
                return e;
            };
            {
                let dir = bun.openDir(cache_dir, tmp_name) catch e => {
                    cache_dir.deleteTree(tmp_name) catch {};
                    return e;
                };
                defer dir.close();
                dir.deleteTree(".git") catch {};

                if (resolved.len > 0) insert_tag: {
                    const git_tag = dir.createFileZ(".bun-tag", { truncate: true }) catch break :insert_tag;
                    const _git_tag_guard = CloseGuard<@TypeOf(git_tag)>{ handle: git_tag };
                    git_tag.writeAll(resolved) catch {
                        dir.deleteFileZ(".bun-tag") catch {};
                    };
                }
            }

            cache_dir.rename(tmp_name, folder_name) catch {
                cache_dir.deleteTree(tmp_name) catch {};
            };

            break :brk bun.openDir(cache_dir, folder_name)?;
        };
        const _package_dir_guard = CloseGuard<@TypeOf(package_dir)>{ handle: package_dir };

        const json_res = bun.sys.File.readFileFrom(package_dir, "package.json", allocator).unwrap() catch e => {
            if (e == error.ENOENT) {
                // allow git dependencies without package.json
                return {
                    url: url,
                    resolved: resolved,
                };
            }

            log.addErrorFmt(
                null,
                logger.Loc.Empty,
                allocator,
                "\"package.json\" for \"{s}\" failed to open: {s}",
                .{ name, @errorName(e) },
            ) catch unreachable;
            return error.InstallFailed;
        };
        const json_file = json_res[0];
        const json_buf = json_res[1];
        const _json_file_guard = CloseGuard<@TypeOf(json_file)>{ handle: json_file };

        const pkg_dir_path = strings.withoutTrailingSlash(bun.getFdPath(
            bun.FD.fromStdDir(package_dir),
            &bufs.json_path_buf,
        ) catch e => {
            log.addErrorFmt(
                null,
                logger.Loc.Empty,
                allocator,
                "\"package.json\" for \"{s}\" failed to resolve: {s}",
                .{ name, @errorName(e) },
            ) catch unreachable;
            return error.InstallFailed;
        });
        const pkg_suffix = std.fs.path.sep_str ++ "package.json";
        if (pkg_dir_path.len + pkg_suffix.len >= bufs.json_path_buf.len) {
            log.addErrorFmt(
                null,
                logger.Loc.Empty,
                allocator,
                "\"package.json\" for \"{s}\" failed to resolve: NameTooLong",
                .{ name },
            ) catch unreachable;
            return error.InstallFailed;
        }
        @memcpy(bufs.json_path_buf[pkg_dir_path.len .. pkg_dir_path.len + pkg_suffix.len], pkg_suffix);
        const json_path = bufs.json_path_buf[0 .. pkg_dir_path.len + pkg_suffix.len];

        const ret_json_path = FileSystem.instance.dirname_store.append(@TypeOf(json_path), json_path)?;
        return {
            url: url,
            resolved: resolved,
            json: {
                path: ret_json_path,
                buf: json_buf,
            },
        };
    }
}

type string = []const u8;

import Dependency from "./dependency.zig";
import DotEnv from "../dotenv/env_loader.zig";
import Environment from "../bun_core/env.zig";
import hosted_git_info from "./hosted_git_info.zig";
import fs_mod from "../resolver/fs.zig";
const FileSystem = fs_mod.FileSystem;

import Install from "./install.zig";
const ExtractData = Install.ExtractData;
const PackageManager = Install.PackageManager;

import bun from "bun";
const OOM = bun.OOM;
const Path = bun.path;
const logger = bun.logger;
const strings = bun.strings;
const File = bun.sys.File;

const Semver = bun.Semver;
const String = Semver.String;
