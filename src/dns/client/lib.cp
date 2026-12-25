// Source: bun-v1.5.0 src/dns/client/lib.rs | Eco: standalone
// A DNS stub resolver without I/O of its own. Modeled on c-ares.

pub import cache from "./cache.cp";
pub import client from "./client.cp";
pub import config from "./config.cp";
pub import err_mod from "./error.cp";
pub import hosts from "./hosts.cp";
pub import lookup from "./lookup.cp";
pub import message from "./message.cp";
pub import name from "./name.cp";
pub import servers from "./servers.cp";
pub import sort from "./sort.cp";
pub import system from "./system.cp";
pub import transport from "./transport.cp";

pub const Answer = client.Answer;
pub const Answers = client.Answers;
pub const Client = client.Client;
pub const Options = client.Options;
pub const Reply = client.Reply;
pub const Config = config.Config;
pub const DnsFault = err_mod.DnsFault;
pub const Family = lookup.Family;
pub const Address = message.Address;
pub const Record = message.Record;
pub const RecordType = message.RecordType;
pub const Records = message.Records;
pub const Strings = message.Strings;
pub const Name = name.Name;
pub const isHostnameByte = name.isHostnameByte;
pub const Events = system.Events;
pub const FileStamp = system.FileStamp;
pub const Route = system.Route;
pub const Socket = system.Socket;
pub const SocketFault = system.SocketFault;
pub const SocketId = system.SocketId;
pub const System = system.System;
pub const Transport = system.Transport;
pub const Variable = system.Variable;

pub const DEFAULT_PORT: u16 = 53;
