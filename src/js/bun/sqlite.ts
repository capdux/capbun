// Hardcoded module "sqlite"
import type * as SqliteTypes from "bun:sqlite";

const kSafeIntegersFlag = 1 << 1;
const kStrictFlag = 1 << 2;
const kOwnedByDatabaseFlag = 1 << 3;
const kPrepareOwned = Symbol("prepareOwned");

const defineProperties = Object.defineProperties;
const toStringTag = Symbol.toStringTag;
const isArray = Array.isArray;
const isTypedArray = ArrayBuffer.isView;

function validateNoNullBytes(value: unknown, name: string) {
  if (typeof value === "string" && value.includes("\0")) {
    const err = new TypeError(
      `The argument '${name}' must be a string without null bytes. Received ${JSON.stringify(value)}`,
    ) as TypeError & { code: string };
    err.code = "ERR_INVALID_ARG_VALUE";
    throw err;
  }
}

const { 0: SQL, 1: internalFieldTuple }: { 0: CppSQL; 1: TODO } = $cpp(
  "JSSQLStatement.cpp",
  "createJSSQLStatementConstructor",
);

function createChangesObject() {
  return {
    changes: $getInternalField(internalFieldTuple, 0),
    lastInsertRowid: $getInternalField(internalFieldTuple, 1),
  };
}

const constants = {
  SQLITE_OPEN_READONLY: 0x00000001 /* Ok for sqlite3_open_v2() */,
  SQLITE_OPEN_READWRITE: 0x00000002 /* Ok for sqlite3_open_v2() */,
  SQLITE_OPEN_CREATE: 0x00000004 /* Ok for sqlite3_open_v2() */,
  SQLITE_OPEN_DELETEONCLOSE: 0x00000008 /* VFS only */,
  SQLITE_OPEN_EXCLUSIVE: 0x00000010 /* VFS only */,
  SQLITE_OPEN_AUTOPROXY: 0x00000020 /* VFS only */,
  SQLITE_OPEN_URI: 0x00000040 /* Ok for sqlite3_open_v2() */,
  SQLITE_OPEN_MEMORY: 0x00000080 /* Ok for sqlite3_open_v2() */,
  SQLITE_OPEN_MAIN_DB: 0x00000100 /* VFS only */,
  SQLITE_OPEN_TEMP_DB: 0x00000200 /* VFS only */,
  SQLITE_OPEN_TRANSIENT_DB: 0x00000400 /* VFS only */,
  SQLITE_OPEN_MAIN_JOURNAL: 0x00000800 /* VFS only */,
  SQLITE_OPEN_TEMP_JOURNAL: 0x00001000 /* VFS only */,
  SQLITE_OPEN_SUBJOURNAL: 0x00002000 /* VFS only */,
  SQLITE_OPEN_SUPER_JOURNAL: 0x00004000 /* VFS only */,
  SQLITE_OPEN_NOMUTEX: 0x00008000 /* Ok for sqlite3_open_v2() */,
  SQLITE_OPEN_FULLMUTEX: 0x00010000 /* Ok for sqlite3_open_v2() */,
  SQLITE_OPEN_SHAREDCACHE: 0x00020000 /* Ok for sqlite3_open_v2() */,
  SQLITE_OPEN_PRIVATECACHE: 0x00040000 /* Ok for sqlite3_open_v2() */,
  SQLITE_OPEN_WAL: 0x00080000 /* VFS only */,
  SQLITE_OPEN_NOFOLLOW: 0x01000000 /* Ok for sqlite3_open_v2() */,
  SQLITE_OPEN_EXRESCODE: 0x02000000 /* Extended result codes */,
  SQLITE_PREPARE_PERSISTENT: 0x01,
  SQLITE_PREPARE_NORMALIZE: 0x02,
  SQLITE_PREPARE_NO_VTAB: 0x04,

  SQLITE_DESERIALIZE_READONLY: 0x00000004 /* Ok for sqlite3_deserialize() */,

  SQLITE_FCNTL_LOCKSTATE: 1,
  SQLITE_FCNTL_GET_LOCKPROXYFILE: 2,
  SQLITE_FCNTL_SET_LOCKPROXYFILE: 3,
  SQLITE_FCNTL_LAST_ERRNO: 4,
  SQLITE_FCNTL_SIZE_HINT: 5,
  SQLITE_FCNTL_CHUNK_SIZE: 6,
  SQLITE_FCNTL_FILE_POINTER: 7,
  SQLITE_FCNTL_SYNC_OMITTED: 8,
  SQLITE_FCNTL_WIN32_AV_RETRY: 9,
  SQLITE_FCNTL_PERSIST_WAL: 10,
  SQLITE_FCNTL_OVERWRITE: 11,
  SQLITE_FCNTL_VFSNAME: 12,
  SQLITE_FCNTL_POWERSAFE_OVERWRITE: 13,
  SQLITE_FCNTL_PRAGMA: 14,
  SQLITE_FCNTL_BUSYHANDLER: 15,
  SQLITE_FCNTL_TEMPFILENAME: 16,
  SQLITE_FCNTL_MMAP_SIZE: 18,
  SQLITE_FCNTL_TRACE: 19,
  SQLITE_FCNTL_HAS_MOVED: 20,
  SQLITE_FCNTL_SYNC: 21,
  SQLITE_FCNTL_COMMIT_PHASETWO: 22,
  SQLITE_FCNTL_WIN32_SET_HANDLE: 23,
  SQLITE_FCNTL_WAL_BLOCK: 24,
  SQLITE_FCNTL_ZIPVFS: 25,
  SQLITE_FCNTL_RBU: 26,
  SQLITE_FCNTL_VFS_POINTER: 27,
  SQLITE_FCNTL_JOURNAL_POINTER: 28,
  SQLITE_FCNTL_WIN32_GET_HANDLE: 29,
  SQLITE_FCNTL_PDB: 30,
  SQLITE_FCNTL_BEGIN_ATOMIC_WRITE: 31,
  SQLITE_FCNTL_COMMIT_ATOMIC_WRITE: 32,
  SQLITE_FCNTL_ROLLBACK_ATOMIC_WRITE: 33,
  SQLITE_FCNTL_LOCK_TIMEOUT: 34,
  SQLITE_FCNTL_DATA_VERSION: 35,
  SQLITE_FCNTL_SIZE_LIMIT: 36,
  SQLITE_FCNTL_CKPT_DONE: 37,
  SQLITE_FCNTL_RESERVE_BYTES: 38,
  SQLITE_FCNTL_CKPT_START: 39,
  SQLITE_FCNTL_EXTERNAL_READER: 40,
  SQLITE_FCNTL_CKSM_FILE: 41,
  SQLITE_FCNTL_RESET_CACHE: 42,
};

// This is interface is the JS equivalent of what JSSQLStatement.cpp defines
interface CppSQLStatement {
  run: (...args: TODO[]) => TODO;
  get: (...args: TODO[]) => TODO;
  all: (...args: TODO[]) => TODO;
  iterate: (...args: TODO[]) => TODO;
  next: () => TODO;
  reset: () => void;
  as: (...args: TODO[]) => TODO;
  values: (...args: TODO[]) => TODO;
  raw: (...args: TODO[]) => TODO;
  finalize: (...args: TODO[]) => TODO;
  toString: (...args: TODO[]) => TODO;
  isFinalized: boolean;
  columns: string[];
  columnsCount: number;
  paramsCount: number;
  columnTypes: string[];
  declaredTypes: (string | null)[];
  safeIntegers: boolean;
  readonly: boolean;
  $setColumnNameTransform(transform: ((name: string) => string) | null | undefined): void;
  $runTail(sql: string): number | undefined;
}

interface CppSQL {
  open(filename: string, flags: number, db: Database): TODO;
  isInTransaction(handle: TODO): boolean;
  loadExtension(handle: TODO, name: string, entryPoint: string): void;
  serialize(handle: TODO, name: string): Buffer;
  deserialize(
    serialized: NodeJS.TypedArray | ArrayBufferLike,
    openFlags: number,
    deserializeFlags: number,
    finalizationTarget?: Database,
  ): TODO;
  fcntl(handle: TODO, ...args: TODO[]): TODO;
  close(handle: TODO, throwOnError: boolean): void;
  setCustomSQLite(path: string): void;
}

let controllers: WeakMap<Database, any> | undefined;

class Statement {
  constructor(raw: CppSQLStatement) {
    this.#raw = raw;

    switch (raw.paramsCount) {
      case 0: {
        this.get = this.#getNoArgs;
        this.all = this.#allNoArgs;
        this.iterate = this.#iterateNoArgs;
        this.values = this.#valuesNoArgs;
        this.raw = this.#rawNoArgs;
        this.run = this.#runNoArgs;
        break;
      }
      default: {
        this.get = this.#get;
        this.all = this.#all;
        this.iterate = this.#iterate;
        this.values = this.#values;
        this.raw = this.#rawValues;
        this.run = this.#run;
        break;
      }
    }
  }

  #raw: CppSQLStatement;
  #generation = 0;

  get: SqliteTypes.Statement["get"];
  all: SqliteTypes.Statement["all"];
  iterate: SqliteTypes.Statement["iterate"];
  values: SqliteTypes.Statement["values"];
  raw: SqliteTypes.Statement["raw"];
  run: SqliteTypes.Statement["run"];
  get isFinalized() {
    return this.#raw.isFinalized;
  }

  toJSON() {
    return {
      sql: this.native.toString(),
      isFinalized: this.isFinalized,
      paramsCount: this.paramsCount,
      columnNames: this.columnNames,
    };
  }

  get [toStringTag]() {
    return `"${this.native.toString()}"`;
  }

  toString() {
    return this.native.toString();
  }

  get native() {
    return this.#raw;
  }

  #getNoArgs() {
    this.#generation++;
    return this.#raw.get();
  }

  #allNoArgs() {
    this.#generation++;
    return this.#raw.all();
  }

  #iterateNoArgs() {
    const gen = ++this.#generation;
    return this.#iterateLoop(gen);
  }

  *#iterateLoop(gen: number, firstArg?: any, spread = false) {
    let done = false;
    try {
      if (gen !== this.#generation) {
        throw new Error("This iterator was invalidated: its statement was run again");
      }
      let res =
        firstArg !== undefined
          ? spread
            ? this.#raw.iterate(...firstArg)
            : this.#raw.iterate(firstArg)
          : this.#raw.iterate();
      while (res) {
        yield res;
        if (gen !== this.#generation) {
          throw new Error("This iterator was invalidated: its statement was run again");
        }
        res = this.#raw.next();
      }
      done = true;
    } finally {
      if (!done && gen === this.#generation && !this.#raw.isFinalized) {
        this.#raw.reset();
      }
    }
  }

  #valuesNoArgs() {
    this.#generation++;
    return this.#raw.values();
  }

  #rawNoArgs() {
    this.#generation++;
    return this.#raw.raw();
  }

  #runNoArgs() {
    this.#generation++;
    this.#raw.run(internalFieldTuple);

    return createChangesObject();
  }

  safeIntegers(updatedValue?: boolean) {
    if (updatedValue !== undefined) {
      this.#raw.safeIntegers = !!updatedValue;
      return this;
    }

    return this.#raw.safeIntegers;
  }

  as(ClassType: any) {
    this.#raw.as(ClassType);

    return this;
  }

  #get(...args) {
    if (args.length === 0) return this.#getNoArgs();
    this.#generation++;
    var arg0 = args[0];
    // ["foo"] => ["foo"]
    // ("foo") => ["foo"]
    // (Uint8Array(1024)) => [Uint8Array]
    // (123) => [123]
    return !isArray(arg0) && (!arg0 || typeof arg0 !== "object" || isTypedArray(arg0))
      ? this.#raw.get(args)
      : this.#raw.get(...args);
  }

  #all(...args) {
    if (args.length === 0) return this.#allNoArgs();
    this.#generation++;
    var arg0 = args[0];
    // ["foo"] => ["foo"]
    // ("foo") => ["foo"]
    // (Uint8Array(1024)) => [Uint8Array]
    // (123) => [123]
    return !isArray(arg0) && (!arg0 || typeof arg0 !== "object" || isTypedArray(arg0))
      ? this.#raw.all(args)
      : this.#raw.all(...args);
  }

  #iterate(...args) {
    if (args.length === 0) return this.#iterateNoArgs();
    const gen = ++this.#generation;
    var arg0 = args[0];
    // ["foo"] => ["foo"]
    // ("foo") => ["foo"]
    // (Uint8Array(1024)) => [Uint8Array]
    // (123) => [123]
    return !isArray(arg0) && (!arg0 || typeof arg0 !== "object" || isTypedArray(arg0))
      ? this.#iterateLoop(gen, args, false)
      : this.#iterateLoop(gen, args, true);
  }

  #values(...args) {
    if (args.length === 0) return this.#valuesNoArgs();
    this.#generation++;
    var arg0 = args[0];
    // ["foo"] => ["foo"]
    // ("foo") => ["foo"]
    // (Uint8Array(1024)) => [Uint8Array]
    // (123) => [123]
    return !isArray(arg0) && (!arg0 || typeof arg0 !== "object" || isTypedArray(arg0))
      ? this.#raw.values(args)
      : this.#raw.values(...args);
  }

  #rawValues(...args) {
    if (args.length === 0) return this.#rawNoArgs();
    this.#generation++;
    var arg0 = args[0];
    // ["foo"] => ["foo"]
    // ("foo") => ["foo"]
    // (Uint8Array(1024)) => [Uint8Array]
    // (123) => [123]
    return !isArray(arg0) && (!arg0 || typeof arg0 !== "object" || isTypedArray(arg0))
      ? this.#raw.raw(args)
      : this.#raw.raw(...args);
  }

  #run(...args) {
    if (args.length === 0) {
      this.#runNoArgs();
      return createChangesObject();
    }

    this.#generation++;
    var arg0 = args[0];

    if (!isArray(arg0) && (!arg0 || typeof arg0 !== "object" || isTypedArray(arg0))) {
      this.#raw.run(internalFieldTuple, args);
    } else {
      this.#raw.run(internalFieldTuple, ...args);
    }

    return createChangesObject();
  }

  get columnNames() {
    return this.#raw.columns;
  }

  get columnTypes() {
    this.#generation++;
    return this.#raw.columnTypes;
  }

  get declaredTypes() {
    return this.#raw.declaredTypes;
  }

  get paramsCount() {
    return this.#raw.paramsCount;
  }

  get reader() {
    return this.#raw.columnsCount > 0;
  }

  get readonly() {
    return this.#raw.readonly;
  }

  finalize(...args) {
    return this.#raw.finalize(...args);
  }

  *[Symbol.iterator]() {
    yield* this.#iterateNoArgs();
  }

  [Symbol.dispose]() {
    if (!this.isFinalized) {
      this.finalize();
    }
  }
}

const cachedCount = Symbol.for("Bun.Database.cache.count");

class Database implements SqliteTypes.Database {
  constructor(
    filenameGiven: string | undefined | NodeJS.TypedArray | Buffer<ArrayBufferLike>,
    options?: SqliteTypes.DatabaseOptions | number,
  ) {
    if (typeof filenameGiven === "undefined") {
    } else if (typeof filenameGiven !== "string") {
      if (isTypedArray(filenameGiven) || filenameGiven instanceof ArrayBuffer) {
        let deserializeFlags = 0;
        if (options && typeof options === "object") {
          if (options.strict) {
            this.#internalFlags |= kStrictFlag;
          }

          if (options.safeIntegers) {
            this.#internalFlags |= kSafeIntegersFlag;
          }

          if (options.readonly) {
            deserializeFlags |= constants.SQLITE_DESERIALIZE_READONLY;
          }
        }

        const [handle, memory] = Database.#deserialize(filenameGiven, this.#internalFlags, deserializeFlags, this);
        this.#handle = handle;
        this.#memory = memory;
        this.filename = ":memory:";

        return;
      }

      throw new TypeError(`Expected 'filename' to be a string, got '${typeof filenameGiven}'`);
    }

    validateNoNullBytes(filenameGiven, "filename");
    var filename = typeof filenameGiven === "string" ? filenameGiven.trim() : ":memory:";
    var flags = constants.SQLITE_OPEN_READWRITE | constants.SQLITE_OPEN_CREATE;
    if (typeof options === "object" && options) {
      if ("readOnly" in options) throw new TypeError('Misspelled option "readOnly" should be "readonly"');

      const readonly = options.readonly === undefined ? undefined : Boolean(options.readonly);
      const create = options.create === undefined ? undefined : Boolean(options.create);
      const readwrite = options.readwrite === undefined ? undefined : Boolean(options.readwrite);

      const isReadOnly = readonly === true || readwrite === false;
      const isWriteOrCreate = create === true || readwrite === true;
      if (isReadOnly && isWriteOrCreate) {
        throw new TypeError(
          'A read-only database ("readonly: true" or "readwrite: false") cannot have "create: true" or "readwrite: true"',
        );
      }

      if (isReadOnly) {
        flags = constants.SQLITE_OPEN_READONLY;
      } else if (create === true || (create === undefined && readwrite === undefined)) {
        flags = constants.SQLITE_OPEN_READWRITE | constants.SQLITE_OPEN_CREATE;
      } else {
        flags = constants.SQLITE_OPEN_READWRITE;
      }

      if (options.safeIntegers) {
        this.#internalFlags |= kSafeIntegersFlag;
      }

      if (options.strict) {
        this.#internalFlags |= kStrictFlag;
      }
    } else if (typeof options === "number") {
      flags = options;
    }

    const anonymous = filename === "" || filename === ":memory:";
    if (anonymous && (flags & constants.SQLITE_OPEN_READONLY) !== 0) {
      throw new Error("Cannot open an anonymous database in read-only mode.");
    }

    this.#handle = SQL.open(anonymous ? ":memory:" : filename, flags, this);
    this.filename = filename;
  }

  #internalFlags = 0;
  #handle;
  #queryCache: Map<string, Statement> = new Map();
  filename;
  get handle() {
    return this.#handle;
  }

  get inTransaction() {
    return SQL.isInTransaction(this.#handle);
  }

  static open(filename, options) {
    return new Database(filename, options);
  }

  loadExtension(name, entryPoint) {
    validateNoNullBytes(name, "extension");
    validateNoNullBytes(entryPoint, "entryPoint");
    return SQL.loadExtension(this.#handle, name, entryPoint);
  }

  serialize(optionalName?: string) {
    validateNoNullBytes(optionalName, "name");
    return SQL.serialize(this.#handle, optionalName || "main");
  }

  static #deserialize(
    serialized: NodeJS.TypedArray | ArrayBufferLike,
    openFlags: number,
    deserializeFlags: number,
    finalizationTarget?: Database,
  ) {
    return SQL.deserialize(serialized, openFlags, deserializeFlags, finalizationTarget);
  }

  static deserialize(
    serialized: NodeJS.TypedArray | ArrayBufferLike,
    options: boolean | { readonly?: boolean; strict?: boolean; safeIntegers?: boolean } = false,
  ) {
    if (!isTypedArray(serialized) && !(serialized instanceof ArrayBuffer)) {
      throw new TypeError(`Expected 'serialized' to be a TypedArray or ArrayBuffer, got '${typeof serialized}'`);
    }
    if (typeof options === "boolean") {
      // Maintain backward compatibility with existing API
      return new Database(serialized, { readonly: options });
    } else if (options && typeof options === "object") {
      return new Database(serialized, options);
    } else {
      return new Database(serialized, 0);
    }
  }

  [Symbol.dispose]() {
    this.close(true);
  }

  static setCustomSQLite(path) {
    validateNoNullBytes(path, "path");
    return SQL.setCustomSQLite(path);
  }

  fileControl(_cmd, _arg) {
    const handle = this.#handle;

    if (arguments.length === 1 || (arguments.length === 2 && typeof arguments[0] !== "string")) {
      return SQL.fcntl(handle, null, arguments[0], arguments[1]);
    }

    validateNoNullBytes(arguments[0], "zDbName");
    return SQL.fcntl(handle, ...arguments);
  }

  #memory: CppSQLStatement | undefined;

  close(throwOnError = false) {
    // native close finalizes every kOwnedByDatabaseFlag statement (query cache + transaction controller)
    this.#queryCache.$clear();
    this.#memory = undefined;
    controllers?.delete(this);
    return SQL.close(this.#handle, throwOnError);
  }
  clearQueryCache() {
    this.#queryCache.$forEach(stmt => stmt.finalize());
    this.#queryCache.$clear();
  }

  run(query, ...params) {
    if (params.length === 0) {
      SQL.run(this.#handle, this.#internalFlags, internalFieldTuple, query);
      return createChangesObject();
    }

    var arg0 = params[0];
    if (!isArray(arg0) && (!arg0 || typeof arg0 !== "object" || isTypedArray(arg0))) {
      SQL.run(this.#handle, this.#internalFlags, internalFieldTuple, query, params);
    } else {
      SQL.run(this.#handle, this.#internalFlags, internalFieldTuple, query, ...params);
    }

    return createChangesObject();
  }

  prepare(query: string, params: any[] | undefined, flags: number = 0) {
    return new Statement(SQL.prepare(this.#handle, query, params, flags || 0, this.#internalFlags));
  }

  [kPrepareOwned](query: string, flags: number) {
    return new Statement(
      SQL.prepare(this.#handle, query, undefined, flags, this.#internalFlags | kOwnedByDatabaseFlag),
    );
  }

  static MAX_QUERY_CACHE_SIZE = 20;

  get [cachedCount]() {
    return this.#queryCache.$size;
  }

  query(query) {
    if (typeof query !== "string") {
      throw new TypeError(`Expected 'query' to be a string, got '${typeof query}'`);
    }

    if (query.length === 0) {
      throw new Error("SQL query cannot be empty.");
    }

    const cache = this.#queryCache;
    let stmt = cache.$get(query);
    if (stmt !== undefined) {
      // LRU: re-insert so the most recently used key is last
      cache.$delete(query);
      if (stmt.isFinalized) stmt = this[kPrepareOwned](query, constants.SQLITE_PREPARE_PERSISTENT);
      cache.$set(query, stmt);
      return stmt;
    }

    const shouldCache = query.length <= 64 * 1024;
    stmt = this[kPrepareOwned](query, shouldCache ? constants.SQLITE_PREPARE_PERSISTENT : 0);
    const max = Database.MAX_QUERY_CACHE_SIZE;
    if (shouldCache && max > 0) {
      // evicted statements stay usable; close() still finalizes them via kOwnedByDatabaseFlag
      if (cache.$size >= max) cache.$delete(cache.$keys().next().value);
      cache.$set(query, stmt);
    }
    return stmt;
  }

  // Code for transactions is largely copied from better-sqlite3
  // https://github.com/JoshuaWise/better-sqlite3/blob/master/lib/methods/transaction.js
  // thank you @JoshuaWise!
  transaction(fn, self) {
    if (typeof fn !== "function") throw new TypeError("Expected first argument to be a function");

    const db = this;
    const controller = getController(db, self);

    // Each version of the transaction function has these same properties
    const properties = {
      default: { value: wrapTransaction(fn, db, controller.default) },
      deferred: { value: wrapTransaction(fn, db, controller.deferred) },
      immediate: {
        value: wrapTransaction(fn, db, controller.immediate),
      },
      exclusive: {
        value: wrapTransaction(fn, db, controller.exclusive),
      },
      database: { value: this, enumerable: true },
    };

    defineProperties(properties.default.value, properties);
    defineProperties(properties.deferred.value, properties);
    defineProperties(properties.immediate.value, properties);
    defineProperties(properties.exclusive.value, properties);

    // Return the default version of the transaction function
    return properties.default.value;
  }
}

// @ts-expect-error
Database.prototype.exec = Database.prototype.run;

// Return the database's cached transaction controller, or create a new one
const getController = (db, _self) => {
  let controller = (controllers ||= new WeakMap()).get(db);
  if (!controller) {
    const shared = {
      commit: db[kPrepareOwned]("COMMIT", 0),
      rollback: db[kPrepareOwned]("ROLLBACK", 0),
      savepoint: db[kPrepareOwned]("SAVEPOINT `\t_bs3.\t`", 0),
      release: db[kPrepareOwned]("RELEASE `\t_bs3.\t`", 0),
      rollbackTo: db[kPrepareOwned]("ROLLBACK TO `\t_bs3.\t`", 0),
    };

    controllers.set(
      db,
      (controller = {
        default: Object.assign({ begin: db[kPrepareOwned]("BEGIN", 0) }, shared),
        deferred: Object.assign({ begin: db[kPrepareOwned]("BEGIN DEFERRED", 0) }, shared),
        immediate: Object.assign({ begin: db[kPrepareOwned]("BEGIN IMMEDIATE", 0) }, shared),
        exclusive: Object.assign({ begin: db[kPrepareOwned]("BEGIN EXCLUSIVE", 0) }, shared),
      }),
    );
  }
  return controller;
};

// Return a new transaction function by wrapping the given function
const wrapTransaction = (fn, db, { begin, commit, rollback, savepoint, release, rollbackTo }) =>
  function transaction(this, ...args) {
    let before, after, undo;
    if (db.inTransaction) {
      before = savepoint;
      after = release;
      undo = rollbackTo;
    } else {
      before = begin;
      after = commit;
      undo = rollback;
    }
    try {
      before.run();
      const result = fn.$apply(this, args);
      if (result instanceof Promise && Bun.peek.status(result) === "rejected") {
        if (db.inTransaction) {
          undo.run();
          if (undo !== rollback) after.run();
        }
      } else {
        after.run();
      }
      return result;
    } catch (ex) {
      if (db.inTransaction) {
        undo.run();
        if (undo !== rollback) after.run();
      }
      throw ex;
    }
  };

// This class is never actually thrown
// so we implement instanceof so that it could theoretically be caught
class SQLiteError extends Error {
  static [Symbol.hasInstance](instance) {
    return instance?.name === "SQLiteError";
  }

  constructor() {
    super();
    throw new Error("SQLiteError can only be constructed by bun:sqlite");
  }
}

export default {
  __esModule: true,
  Database,
  Statement,
  constants,
  default: Database,
  SQLiteError,
};
