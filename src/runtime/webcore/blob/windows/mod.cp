// Source: bun-v1.5.0 src/runtime/webcore/blob/windows/mod.rs | Eco: bun-only

//! Windows file jobs for `Bun.file()` and `Bun.write()`.

import blocking_mod from "./blocking.cp";
import copy_file_mod from "./copy_file.cp";
import job_file_mod from "./job_file.cp";
import read_file_mod from "./read_file.cp";
import write_file_mod from "./write_file.cp";

pub const blocking = blocking_mod;
pub const copy_file = copy_file_mod;
pub const job_file = job_file_mod;
pub const read_file = read_file_mod;
pub const write_file = write_file_mod;

pub const CopyFile = copy_file_mod.CopyFile;
pub const ReadFile = read_file_mod.ReadFile;
pub const WriteFile = write_file_mod.WriteFile;
