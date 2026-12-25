// Source: bun-v1.5.0 src/sys/windows_format/mod.rs | Eco: standalone

//! Encoders and parsers for Windows data formats. They make no system calls.

import adapter_addresses_mod from "./adapter_addresses.cp";
import addr_info_mod from "./addr_info.cp";
import command_line_mod from "./command_line.cp";
import cpu_time_mod from "./cpu_time.cp";
import crt_descriptors_mod from "./crt_descriptors.cp";
import directory_changes_mod from "./directory_changes.cp";
import environment_mod from "./environment.cp";
import file_time_mod from "./file_time.cp";
import icon_mod from "./icon.cp";
import ipc_frame_mod from "./ipc_frame.cp";
import key_input_mod from "./key_input.cp";
import open_flags_mod from "./open_flags.cp";
import path_syntax_mod from "./path_syntax.cp";
import priority_class_mod from "./priority_class.cp";
import product_name_mod from "./product_name.cp";
import reparse_mod from "./reparse.cp";
import version_info_mod from "./version_info.cp";
import wtf16_mod from "./wtf16.cp";

pub const adapter_addresses = adapter_addresses_mod;
pub const addr_info = addr_info_mod;
pub const command_line = command_line_mod;
pub const cpu_time = cpu_time_mod;
pub const crt_descriptors = crt_descriptors_mod;
pub const directory_changes = directory_changes_mod;
pub const environment = environment_mod;
pub const file_time = file_time_mod;
pub const icon = icon_mod;
pub const ipc_frame = ipc_frame_mod;
pub const key_input = key_input_mod;
pub const open_flags = open_flags_mod;
pub const path_syntax = path_syntax_mod;
pub const priority_class = priority_class_mod;
pub const product_name = product_name_mod;
pub const reparse = reparse_mod;
pub const version_info = version_info_mod;
pub const wtf16 = wtf16_mod;

pub const AF_INET: u16 = 2;
pub const AF_INET6: u16 = 23;
