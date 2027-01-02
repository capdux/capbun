import type { PostgresErrorOptions } from "internal/sql/errors";
import type { SSLMode } from "./options";
import type { Query } from "./query";
import type { ArrayType, DatabaseAdapter, OnConnected, SQLHelper } from "./shared";
const {
  SQLDialect,
  SQLResultArray,
  SQLArrayParameter,
  isUnsafeTransactionStart,
} = require("internal/sql/shared") as typeof import("./shared").default;
const {
  SQLQueryFlags,
  symbols: { _results, _handle, _copy },
} = require("internal/sql/query");
function runWithAsyncContext(
  asyncContext: any,
  callback: ((err: Error | null) => void) | undefined,
  thisArg: any,
  err: Error | null,
) {
  if (callback) {
    const prev = $getInternalField($asyncContext, 0);
    $putInternalField($asyncContext, 0, asyncContext);
    try {
      callback.$call(thisArg, err);
    } finally {
      $putInternalField($asyncContext, 0, prev);
    }
  }
}
function isTypedArray(value: any) {
  // Buffer should be treated as a normal object
  // Typed arrays should be treated like an array
  return ArrayBuffer.isView(value) && !Buffer.isBuffer(value);
}

const { PostgresError } = require("internal/sql/errors");
const { describeAddress } = require("internal/sql/options");

const {
  createConnection: createPostgresConnection,
  createQuery: createPostgresQuery,
  init: initPostgres,
} = $zig("postgres.zig", "createBinding") as PostgresDotZig;

const cmds = ["", "INSERT", "DELETE", "UPDATE", "MERGE", "SELECT", "MOVE", "FETCH", "COPY"];

const escapeBackslash = /\\/g;
const escapeQuote = /"/g;

function arrayEscape(value: string) {
  return value.replace(escapeBackslash, "\\\\").replace(escapeQuote, '\\"');
}
const POSTGRES_ARRAY_TYPES = {
  // Boolean
  1000: "BOOLEAN", // bool_array

  // Binary
  1001: "BYTEA", // bytea_array

  // Character types
  1002: "CHAR", // char_array
  1003: "NAME", // name_array
  1009: "TEXT", // text_array
  1014: "CHAR", // bpchar_array
  1015: "VARCHAR", // varchar_array

  // Numeric types
  1005: "SMALLINT", // int2_array
  1006: "INT2VECTOR", // int2vector_array
  1007: "INTEGER", // int4_array
  1016: "BIGINT", // int8_array
  1021: "REAL", // float4_array
  1022: "DOUBLE PRECISION", // float8_array
  1231: "NUMERIC", // numeric_array
  791: "MONEY", // money_array

  // OID types
  1028: "OID", // oid_array
  1010: "TID", // tid_array
  1011: "XID", // xid_array
  1012: "CID", // cid_array

  // JSON types
  199: "JSON", // json_array
  3802: "JSONB", // jsonb (not array)
  3807: "JSONB", // jsonb_array
  4072: "JSONPATH", // jsonpath
  4073: "JSONPATH", // jsonpath_array

  // XML
  143: "XML", // xml_array

  // Geometric types
  1017: "POINT", // point_array
  1018: "LSEG", // lseg_array
  1019: "PATH", // path_array
  1020: "BOX", // box_array
  1027: "POLYGON", // polygon_array
  629: "LINE", // line_array
  719: "CIRCLE", // circle_array

  // Network types
  651: "CIDR", // cidr_array
  1040: "MACADDR", // macaddr_array
  1041: "INET", // inet_array
  775: "MACADDR8", // macaddr8_array

  // Date/Time types
  1182: "DATE", // date_array
  1183: "TIME", // time_array
  1115: "TIMESTAMP", // timestamp_array
  1185: "TIMESTAMPTZ", // timestamptz_array
  1187: "INTERVAL", // interval_array
  1270: "TIMETZ", // timetz_array

  // Bit string types
  1561: "BIT", // bit_array
  1563: "VARBIT", // varbit_array

  // ACL
  1034: "ACLITEM", // aclitem_array

  // System catalog types
  12052: "PG_DATABASE", // pg_database_array
  10052: "PG_DATABASE", // pg_database_array2
};

function isPostgresNumericType(type: string) {
  switch (type) {
    case "BIT": // bit_array
    case "VARBIT": // varbit_array
    case "SMALLINT": // int2_array
    case "INT2VECTOR": // int2vector_array
    case "INTEGER": // int4_array
    case "INT": // int4_array
    case "BIGINT": // int8_array
    case "REAL": // float4_array
    case "DOUBLE PRECISION": // float8_array
    case "NUMERIC": // numeric_array
    case "MONEY": // money_array
      return true;
    default:
      return false;
  }
}
function isPostgresJsonType(type: string) {
  switch (type) {
    case "JSON":
    case "JSONB":
      return true;
    default:
      return false;
  }
}
function getPostgresArrayType(typeId: number) {
  return POSTGRES_ARRAY_TYPES[typeId] || null;
}

function arrayValueSerializer(type: ArrayType, is_numeric: boolean, is_json: boolean, value: any) {
  // we do minimal to none type validation, we just try to format nicely and let the server handle if is valid SQL
  // postgres will try to convert string -> array type
  // postgres will emit a nice error saying what value dont have the expected format outputing the value in the error
  if ($isArray(value) || isTypedArray(value)) {
    if (!value.length) return "{}";
    const delimiter = type === "BOX" ? ";" : ",";
    return `{${value.map(arrayValueSerializer.bind(this, type, is_numeric, is_json)).join(delimiter)}}`;
  }

  switch (typeof value) {
    case "undefined":
      return "null";
    case "string":
      if (is_json) {
        return `"${arrayEscape(JSON.stringify(value))}"`;
      }
      return `"${arrayEscape(value)}"`;

    case "bigint":
    case "number":
      if (is_numeric || is_json) {
        return "" + value;
      }
      return `"${value}"`;
    case "boolean":
      switch (type) {
        case "BOOLEAN":
          return value === true ? "t" : "f";
        case "JSON":
        case "JSONB":
          return value === true ? "true" : "false";
        default:
          if (is_numeric) {
            // convert to int if is a numeric array
            return "" + (value ? 1 : 0);
          }
          // fallback to string
          return value === true ? '"true"' : '"false"';
      }
    default:
      if (value instanceof Date) {
        const isoValue = value.toISOString();
        if (is_json) {
          return `"${arrayEscape(JSON.stringify(isoValue))}"`;
        }
        return `"${arrayEscape(isoValue)}"`;
      }
      if (Buffer.isBuffer(value)) {
        const hexValue = value.toString("hex");
        // bytea array
        if (type === "BYTEA") {
          return `"\\x${arrayEscape(hexValue)}"`;
        }
        if (is_json) {
          return `"${arrayEscape(JSON.stringify(hexValue))}"`;
        }
        return `"${arrayEscape(hexValue)}"`;
      }
      // fallback to JSON.stringify
      return `"${arrayEscape(JSON.stringify(value))}"`;
  }
}
function getArrayType(typeNameOrID: number | ArrayType | undefined = undefined): ArrayType {
  const typeOfType = typeof typeNameOrID;
  if (typeOfType === "number") {
    return getPostgresArrayType(typeNameOrID as number) ?? "JSON";
  }
  if (typeOfType === "string") {
    const type = (typeNameOrID as string).toUpperCase();
    // Allow `NUMERIC(10,2)`, `CHARACTER VARYING(255)`, `MYSCHEMA.MY_ENUM`,
    // `TIMESTAMP(3) WITH TIME ZONE`: identifier words separated by spaces or
    // dots, each optionally followed by a `(digits[,digits])` modifier.
    // Parentheses may only wrap digit lists so the value can never close the
    // enclosing expression and break out of the `$N::${type}[]` cast.
    if (
      !/^[A-Z_][A-Z0-9_]*(\( *[0-9]+( *, *[0-9]+)* *\))?([ .][A-Z_][A-Z0-9_]*(\( *[0-9]+( *, *[0-9]+)* *\))?)*$/.test(
        type,
      )
    ) {
      throw $ERR_INVALID_ARG_VALUE("type", typeNameOrID, "must be a valid PostgreSQL type name");
    }
    return type;
  }
  // default to JSON so we accept most of the types
  return "JSON";
}
function serializeArray(values: any[], type: ArrayType) {
  if (!$isArray(values) && !isTypedArray(values)) return values;

  if (!values.length) return "{}";

  // Only _box (1020) has the ';' delimiter for arrays, all other types use the ',' delimiter
  const delimiter = type === "BOX" ? ";" : ",";

  return `{${values.map(arrayValueSerializer.bind(this, type, isPostgresNumericType(type), isPostgresJsonType(type))).join(delimiter)}}`;
}

function wrapPostgresError(error: Error | PostgresErrorOptions) {
  if (Error.isError(error)) {
    return error;
  }
  return new PostgresError(error.message, error);
}

initPostgres(
  function onResolvePostgresQuery(query, result, commandTag, count, queries, is_last, statement) {
    if (is_last) {
      if (queries) {
        const queriesIndex = queries.indexOf(query);
        if (queriesIndex !== -1) {
          queries.splice(queriesIndex, 1);
        }
      }
      try {
        query.resolve(query[_results]);
      } catch {}
      return;
    }
    $assert(result instanceof SQLResultArray, "Invalid result array");
    // prepare for next query
    query[_handle].setPendingValue(new SQLResultArray());
    SQLResultArray.describe(result, query[_handle], statement);

    if (typeof commandTag === "string") {
      if (commandTag.length > 0) {
        result.command = commandTag;
      }
    } else {
      result.command = cmds[commandTag];
    }

    result.count = count || 0;
    const last_result = query[_results];

    if (!last_result) {
      query[_results] = result;
    } else {
      if (last_result instanceof SQLResultArray) {
        // multiple results
        query[_results] = [last_result, result];
      } else {
        // 3 or more results
        last_result.push(result);
      }
    }
  },

  function onRejectPostgresQuery(
    query: Query<any, any>,
    reject: Error | PostgresErrorOptions,
    queries: Query<any, any>[],
  ) {
    reject = wrapPostgresError(reject);
    if (queries) {
      const queriesIndex = queries.indexOf(query);
      if (queriesIndex !== -1) {
        queries.splice(queriesIndex, 1);
      }
    }

    try {
      query.reject(reject as Error);
    } catch {}
  },
);

export interface PostgresDotZig {
  init: (
    onResolveQuery: (
      query: Query<any, any>,
      result: SQLResultArray,
      commandTag: string,
      count: number,
      queries: any,
      is_last: boolean,
      statement: any,
    ) => void,
    onRejectQuery: (query: Query<any, any>, err: Error, queries) => void,
  ) => void;
  createConnection: (
    hostname: string | undefined,
    port: number,
    username: string,
    password: string,
    databae: string,
    sslmode: SSLMode,
    tls: Bun.TLSOptions | boolean | null | Bun.BunFile, // boolean true => empty TLSOptions object `{}`, boolean false or null => nothing
    query: string,
    path: string,
    onConnected: (err: Error | null, connection: $ZigGeneratedClasses.PostgresSQLConnection) => void,
    onDisconnected: (err: Error | null, connection: $ZigGeneratedClasses.PostgresSQLConnection) => void,
    idleTimeout: number,
    connectionTimeout: number,
    maxLifetime: number,
    useUnnamedPreparedStatements: boolean,
  ) => $ZigGeneratedClasses.PostgresSQLConnection;
  createQuery: (
    sql: string,
    values: unknown[],
    pendingValue: SQLResultArray,
    columns: string[] | undefined,
    bigint: boolean,
    simple: boolean,
  ) => $ZigGeneratedClasses.PostgresSQLQuery;
}

const enum SQLCommand {
  insert = 0,
  update = 1,
  updateSet = 2,
  where = 3,
  in = 4,
  none = -1,
}
export type { SQLCommand };

function commandToString(command: SQLCommand): string {
  switch (command) {
    case SQLCommand.insert:
      return "INSERT";
    case SQLCommand.updateSet:
    case SQLCommand.update:
      return "UPDATE";
    case SQLCommand.in:
    case SQLCommand.where:
      return "WHERE";
    default:
      return "";
  }
}

function detectCommand(query: string): SQLCommand {
  const text = query.toLowerCase().trim();
  const text_len = text.length;

  let token = "";
  let command = SQLCommand.none;
  let quoted = false;
  // we need to reverse search so we find the closest command to the parameter
  for (let i = text_len - 1; i >= 0; i--) {
    const char = text[i];
    switch (char) {
      case " ": // Space
      case "\n": // Line feed
      case "\t": // Tab character
      case "\r": // Carriage return
      case "\f": // Form feed
      case "\v": {
        switch (token) {
          case "insert": {
            return SQLCommand.insert;
          }
          case "update": {
            return SQLCommand.update;
          }
          case "where": {
            return SQLCommand.where;
          }
          case "set": {
            return SQLCommand.updateSet;
          }
          case "in": {
            return SQLCommand.in;
          }
          default: {
            token = "";
            continue;
          }
        }
      }
      default: {
        // skip quoted commands
        if (char === '"') {
          quoted = !quoted;
          continue;
        }
        if (!quoted) {
          token = char + token;
        }
      }
    }
  }
  if (token) {
    switch (token) {
      case "insert":
        return SQLCommand.insert;
      case "update":
        return SQLCommand.update;
      case "where":
        return SQLCommand.where;
      case "set":
        return SQLCommand.updateSet;
      case "in":
        return SQLCommand.in;
      default:
        return SQLCommand.none;
    }
  }
  return command;
}

const enum PooledConnectionState {
  pending = 0,
  connected = 1,
  closed = 2,
}

const enum PooledConnectionFlags {
  /// canBeConnected is used to indicate that at least one time we were able to connect to the database
  canBeConnected = 1 << 0,
  /// reserved is used to indicate that the connection is currently reserved
  reserved = 1 << 1,
  /// preReserved is used to indicate that the connection will be reserved in the future when queryCount drops to 0
  preReserved = 1 << 2,
}

function onQueryFinish(this: PooledPostgresConnection, onClose: (err: Error) => void) {
  this.queries.delete(onClose);
  this.adapter.release(this);
}

function closeNT(onClose: (err: Error) => void, err: Error | null) {
  onClose(err as Error);
}

function saslprep(password: string): string {
  return password
    .replace(/[\u00a0\u1680\u2000-\u200b\u202f\u205f\u3000]/g, " ")
    .replace(/\u034f|\u200d|[\ufe00-\ufe0f]|[\u00ad\u1806\u180b-\u180d\u200c\u2060\ufeff]/g, "")
    .normalize("NFKC");
}

class PooledPostgresConnection {
  static async createConnection(
    options: Bun.SQL.__internal.DefinedPostgresOrMySQLOptions,
    onConnected: (err: Error | null, connection: $ZigGeneratedClasses.PostgresSQLConnection) => void,
    onClose: (err: Error | null) => void,
    login: { saslprep: boolean; otherPassword?: boolean },
    addressInfo: Bun.SQL.__internal.DefinedPostgresOrMySQLOptions = options,
    isClosed?: () => boolean,
  ): Promise<$ZigGeneratedClasses.PostgresSQLConnection | null> {
    const ownOptions = { __proto__: null, ...options } as unknown as typeof options;
    const {
      hostname,
      port,
      username,
      tls,
      query,
      database,
      sslMode,
      idleTimeout = 0,
      connectionTimeout = 30 * 1000,
      maxLifetime = 0,
      prepare = true,
      path,
      transform,
    } = ownOptions;

    let password: Bun.MaybePromise<string> | string | undefined | (() => Bun.MaybePromise<string>) = ownOptions.password;

    try {
      const normalizedSslMode = sslMode === undefined ? 0 : sslMode;
      if (typeof normalizedSslMode !== "number") {
        throw $ERR_INVALID_ARG_TYPE("sslMode", "number", sslMode);
      }
      if (!Number.isInteger(normalizedSslMode) || normalizedSslMode < 0 || normalizedSslMode > 4) {
        throw $ERR_OUT_OF_RANGE(
          "sslMode",
          Number.isInteger(normalizedSslMode) ? ">= 0 and <= 4" : "an integer",
          normalizedSslMode,
        );
      }

      const toTimeoutMs = (value: unknown, fallback: number): number => {
        if (value === undefined) return fallback;
        const n = Number(value);
        return n > 0 && n <= 0x7fffffff ? n | 0 : 0;
      };
      const normalizedIdleTimeout = toTimeoutMs(idleTimeout, 0);
      const normalizedConnectionTimeout = toTimeoutMs(connectionTimeout, 30 * 1000);
      const normalizedMaxLifetime = toTimeoutMs(maxLifetime, 0);

      if (typeof password === "function") {
        password = password();
      }

      if (password && $isPromise(password)) {
        password = await password;
      }

      if (isClosed?.()) {
        return null;
      }

      const rawPassword = String(password || "");
      const preparedPassword = saslprep(rawPassword);
      login.otherPassword ??= preparedPassword !== rawPassword;
      const channelBindingMode =
        ownOptions.channelBinding === "disable" ? 0 : ownOptions.channelBinding === "require" ? 2 : 1;

      let connected = false;
      const nativeOnConnected = (err: Error | null, conn: $ZigGeneratedClasses.PostgresSQLConnection) => {
        if (err) {
          if ((err as any).code === "ERR_POSTGRES_CONNECTION_REFUSED") {
            err.message = `Failed to connect to ${describeAddress(addressInfo)}`;
          }
        } else {
          connected = true;
        }
        onConnected(err, conn);
      };
      const nativeOnClose = (err: Error | null) => {
        if (!connected && err && (err as any).code === "ERR_POSTGRES_CONNECTION_REFUSED") {
          err.message = `Failed to connect to ${describeAddress(addressInfo)}`;
        }
        onClose(err);
      };

      let resolvedTls: any = tls || null;
      if (normalizedSslMode !== 0) {
        const defaultCA: string[] | undefined = (require("node:tls") as any)[
          Symbol.for("::bunDefaultCACertificatesOverride::")
        ];
        if (defaultCA !== undefined) {
          const caToUse =
            defaultCA.length > 0
              ? defaultCA
              : normalizedSslMode >= 3 || (typeof resolvedTls === "object" && resolvedTls !== null && resolvedTls.rejectUnauthorized === true)
                ? [""]
                : undefined;
          if (caToUse !== undefined) {
            if (resolvedTls === true || resolvedTls === null) {
              resolvedTls = { ca: caToUse };
            } else if (
              typeof resolvedTls === "object" &&
              resolvedTls.ca === undefined &&
              resolvedTls.caFile === undefined
            ) {
              resolvedTls = { ...resolvedTls, ca: caToUse };
            }
          }
        }
      }

      return createPostgresConnection(
        hostname,
        Number(port),
        username || "",
        rawPassword,
        database || "",
        // > The default value for sslmode is prefer. As is shown in the table, this
        // makes no sense from a security point of view, and it only promises
        // performance overhead if possible. It is only provided as the default for
        // backward compatibility, and is not recommended in secure deployments.
        normalizedSslMode as SSLMode,
        resolvedTls,
        query || "",
        path || "",
        nativeOnConnected,
        nativeOnClose,
        normalizedIdleTimeout,
        normalizedConnectionTimeout,
        normalizedMaxLifetime,
        !prepare,
        transform?.column.from ?? null,
        channelBindingMode,
        login.saslprep ? preparedPassword : rawPassword,
      );
    } catch (e) {
      // defer so the callback never runs while the adapter is still filling
      // this.connections (it scans that array); mysql.ts does the same
      process.nextTick(closeNT, onClose, e);
      return null;
    }
  }

  adapter: PostgresAdapter;
  connection: $ZigGeneratedClasses.PostgresSQLConnection | null = null;
  state: PooledConnectionState = PooledConnectionState.pending;
  storedError: Error | null = null;
  queries: Set<(err: Error) => void> = new Set();
  onFinish: ((err: Error | null) => void) | null = null;
  connectionInfo: Bun.SQL.__internal.DefinedPostgresOrMySQLOptions;
  flags: number = 0;
  /// queryCount is used to indicate the number of queries using the connection, if a connection is reserved or if its a transaction queryCount will be 1 independently of the number of queries
  queryCount: number = 0;
  connectStartedAt: number = performance.now();
  connectAttempts: number = 0;
  retryTimer: ReturnType<typeof setTimeout> | null = null;
  saslprep: boolean;
  otherPassword: boolean | undefined = undefined;

  #onReady() {
    if (
      this.state === PooledConnectionState.connected &&
      this.connection &&
      !this.connection.inTransaction &&
      !(this.flags & PooledConnectionFlags.reserved)
    ) {
      this.adapter.release(this, true);
    }
  }

  #onConnected(err, _) {
    if (err) {
      err = wrapPostgresError(err);
    } else {
      if (this.otherPassword !== undefined && this.adapter.saslprep === undefined) {
        this.adapter.saslprep = this.saslprep;
      }
      if (this.connection) {
        this.connection.onready = this.#onReady.bind(this);
      }
    }
    const connectionInfo = this.connectionInfo;
    try {
      // user code; a throw must not abort the pool bookkeeping below
      // (the exception keeps propagating after the finally block runs)
      if (connectionInfo && Object.hasOwn(connectionInfo, "onconnect") && connectionInfo.onconnect) {
        runWithAsyncContext(this.adapter.callbackAsyncContext, connectionInfo.onconnect, connectionInfo, err);
      }
    } finally {
      this.storedError = err;
      if (!err) {
        this.flags |= PooledConnectionFlags.canBeConnected;
      }
      this.state = err ? PooledConnectionState.closed : PooledConnectionState.connected;
      const onFinish = this.onFinish;
      if (onFinish) {
        this.queryCount = 0;
        this.flags &= ~PooledConnectionFlags.reserved;
        this.flags &= ~PooledConnectionFlags.preReserved;

        // pool is closed, lets finish the connection
        if (err) {
          onFinish(err);
        } else {
          this.connection?.close();
        }
      } else {
        if (!err) {
          this.adapter.recordConnectionOpened();
        }
        this.adapter.release(this, true);
        if (!err) {
          this.adapter.dialAfterOpen();
        }
      }
    }
  }

  #isConnectFailure(err: Error | null): boolean {
    return err instanceof PostgresError && (err as any).code === "ERR_POSTGRES_CONNECTION_FAILED";
  }

  #canKeepRetrying(): boolean {
    const adapter = this.adapter;
    if (adapter.closed || (adapter.waitingQueue.length === 0 && adapter.reservedQueue.length === 0)) {
      return false;
    }
    const connectionTimeout = $getByIdDirect(adapter.connectionInfo, "connectionTimeout") ?? 30 * 1000;
    return connectionTimeout > 0 && performance.now() - this.connectStartedAt < connectionTimeout;
  }

  static #retryTimerFired(self: PooledPostgresConnection, err: Error | null) {
    self.retryTimer = null;
    if (self.#canKeepRetrying()) {
      self.storedError = null;
      self.#startConnection();
    } else {
      self.#finishClose(err);
    }
  }

  cancelRetry(err: Error | null) {
    if (this.retryTimer !== null) {
      clearTimeout(this.retryTimer);
      this.retryTimer = null;
      this.#finishClose(err);
    } else if (this.connection === null && this.state === PooledConnectionState.pending) {
      this.#finishClose(err);
    }
  }

  #onClose(err, _queries?, isRawError?) {
    if (!isRawError && err) {
      err = wrapPostgresError(err);
      Error.captureStackTrace(err, this.#onClose);
    }
    if (this.state === PooledConnectionState.pending && this.#isConnectFailure(err) && this.#canKeepRetrying()) {
      this.connection = null;
      const delay = Math.min(20 * 2 ** ++this.connectAttempts, 1000);
      this.retryTimer = setTimeout(PooledPostgresConnection.#retryTimerFired, delay, this, err);
      return;
    }
    if (this.otherPassword && (err as any)?.errno === "28P01" && this.connection?.sasl === true) {
      this.otherPassword = false;
      this.saslprep = !this.saslprep;
      this.connection = null;
      this.storedError = null;
      this.#startConnection();
      return;
    }
    this.#finishClose(err);
  }

  #finishClose(err) {
    const established = (this.flags & PooledConnectionFlags.canBeConnected) !== 0;
    const connectionInfo = this.connectionInfo;
    this.state = PooledConnectionState.closed;
    this.connection = null;
    if (!err) err = this.adapter.connectionClosedError();
    this.storedError = err;

    // remove from ready connections if its there
    this.adapter.readyConnections?.delete(this);
    const queries = new Set(this.queries);
    this.queries?.clear?.();
    if (this.queryCount > 0) {
      this.adapter.totalQueries = Math.max(0, this.adapter.totalQueries - this.queryCount);
      this.queryCount = 0;
    }
    this.flags &= ~PooledConnectionFlags.reserved;
    this.flags &= ~PooledConnectionFlags.canBeConnected;

    try {
      // user code; a throw must not abort the query/pool notifications below
      if (connectionInfo && Object.hasOwn(connectionInfo, "onclose") && connectionInfo.onclose && (established || !this.adapter.closed)) {
        runWithAsyncContext(this.adapter.callbackAsyncContext, connectionInfo.onclose, connectionInfo, err);
      }
    } finally {
      // notify all queries that the connection is closed
      for (const onClose of queries) {
        onClose(err);
      }
      const onFinish = this.onFinish;
      if (onFinish) {
        onFinish(err);
      }

      this.adapter.release(this, true, established);
    }
  }

  constructor(connectionInfo: Bun.SQL.__internal.DefinedPostgresOrMySQLOptions, adapter: PostgresAdapter) {
    this.state = PooledConnectionState.pending;
    this.adapter = adapter;
    this.connectionInfo = connectionInfo;
    this.saslprep = adapter.saslprep === true;
    this.#startConnection();
  }

  async #startConnection() {
    this.connection = await PooledPostgresConnection.createConnection(
      this.connectionInfo,
      this.#onConnected.bind(this),
      this.#onClose.bind(this),
      this,
      this.connectionInfo,
      () => this.state === PooledConnectionState.closed || Boolean(this.onFinish),
    );
    if (this.onFinish && this.connection && this.state === PooledConnectionState.pending) {
      this.connection.close();
    }
  }

  onClose(onClose: (err: Error) => void) {
    this.queries.add(onClose);
  }

  bindQuery(query: Query<any, any>, onClose?: (err: Error) => void) {
    if (onClose) this.queries.add(onClose);
    query.finally(onQueryFinish.bind(this, onClose as (err: Error) => void));
  }

  #doRetry() {
    if (this.adapter.closed) {
      return;
    }
    if (this.retryTimer !== null) {
      clearTimeout(this.retryTimer);
      this.retryTimer = null;
    }
    this.connectStartedAt = performance.now();
    this.connectAttempts = 0;
    // reset error and state
    this.storedError = null;
    this.state = PooledConnectionState.pending;
    this.saslprep = this.adapter.saslprep === true;
    this.otherPassword = undefined;
    // retry connection
    this.#startConnection();
  }
  close() {
    try {
      if (this.state === PooledConnectionState.connected) {
        this.connection?.close();
      }
    } catch {}
  }
  flush() {
    this.connection?.flush();
  }
  retry() {
    // if pool is closed, we can't retry
    if (this.adapter.closed) {
      return false;
    }
    // we need to reconnect
    // lets use a retry strategy

    // we can only retry if one day we are able to connect
    if (this.flags & PooledConnectionFlags.canBeConnected) {
      this.#doRetry();
    } else {
      // analyse type of error to see if we can retry
      switch (this.storedError?.code) {
        case "ERR_POSTGRES_UNSUPPORTED_AUTHENTICATION_METHOD":
        case "ERR_POSTGRES_UNKNOWN_AUTHENTICATION_METHOD":
        case "ERR_POSTGRES_TLS_NOT_AVAILABLE":
        case "ERR_POSTGRES_TLS_UPGRADE_FAILED":
        case "ERR_POSTGRES_INVALID_SERVER_SIGNATURE":
        case "ERR_POSTGRES_INVALID_SERVER_KEY":
        case "ERR_POSTGRES_AUTHENTICATION_FAILED_PBKDF2":
        case "ERR_POSTGRES_CHANNEL_BINDING_FAILED":
        case "ERR_POSTGRES_CHANNEL_BINDING_REQUIRED":
        case "ERR_POSTGRES_SASL_NO_KNOWN_MECHANISM":
          // we can't retry these are authentication errors
          return false;
        default:
          // we can retry
          this.#doRetry();
      }
    }
    return true;
  }
}

function escapeChannel(channel: string): string {
  return '"' + channel.replaceAll('"', '""') + '"';
}

interface ListenerEntry {
  channel: string;
  onnotify: (payload: string) => void;
  onlisten?: () => void;
  removed: boolean;
}

interface ChannelState {
  entries: Set<ListenerEntry>;
  listeningPromise: Promise<void> | null;
  subscribed: boolean;
}

class PostgresListener {
  adapter: PostgresAdapter;
  connection: $ZigGeneratedClasses.PostgresSQLConnection | null = null;
  state: "disconnected" | "connecting" | "connected" | "closed" = "disconnected";
  channels: Map<string, ChannelState> = new Map();
  connectPromise: Promise<$ZigGeneratedClasses.PostgresSQLConnection> | null = null;
  connectReject: ((err: Error) => void) | null = null;
  connectKeepAlive: ReturnType<typeof setInterval> | null = null;
  retryTimer: ReturnType<typeof setTimeout> | null = null;
  reconnectAttempts: number = 0;
  closeResolvers: Array<() => void> = [];
  pendingQueries: Set<(err: Error) => void> = new Set();

  constructor(adapter: PostgresAdapter) {
    this.adapter = adapter;
  }

  #ensureConnected(): Promise<$ZigGeneratedClasses.PostgresSQLConnection> {
    if (this.state === "connected" && this.connection) {
      return Promise.resolve(this.connection);
    }
    if (this.connectPromise) {
      return this.connectPromise;
    }
    if (this.state === "closed" || this.adapter.closed) {
      return Promise.$reject(this.adapter.connectionClosedError());
    }

    this.state = "connecting";
    const { promise, resolve, reject } = Promise.withResolvers<$ZigGeneratedClasses.PostgresSQLConnection>();
    this.connectPromise = promise;
    this.connectReject = reject;
    if (this.channels.size > 0 && !this.connectKeepAlive) {
      this.connectKeepAlive = setInterval(() => {}, 1 << 30);
    }
    const clearConnectKeepAlive = () => {
      if (this.connectKeepAlive) {
        clearInterval(this.connectKeepAlive);
        this.connectKeepAlive = null;
      }
    };
    let didConnect = false;

    const opts = {
      ...this.adapter.connectionInfo,
      idleTimeout: 0,
      maxLifetime: 0,
    };

    PooledPostgresConnection.createConnection(
      opts,
      (err, conn) => {
        clearConnectKeepAlive();
        if (this.connectPromise === promise) {
          this.connectPromise = null;
          this.connectReject = null;
        }
        if (this.state === "closed" || this.adapter.closed) {
          if (!err && conn) {
            conn.close();
          }
          reject(this.adapter.connectionClosedError());
          return;
        }
        if (err || !conn) {
          this.state = "disconnected";
          reject(err ? wrapPostgresError(err) : this.adapter.connectionClosedError());
          return;
        }
        didConnect = true;
        this.connection = conn;
        this.state = "connected";
        this.reconnectAttempts = 0;
        if (this.channels.size > 0) {
          conn.ref();
        }
        conn.onnotify = (channel: string, payload: string) => {
          this.#handleNotify(channel, payload);
        };
        const connectionInfo = this.adapter.connectionInfo;
        if (connectionInfo && Object.hasOwn(connectionInfo, "onconnect") && connectionInfo.onconnect) {
          try {
            runWithAsyncContext(this.adapter.callbackAsyncContext, connectionInfo.onconnect, connectionInfo, null);
          } catch (e) {
            reportError(e);
          }
        }
        resolve(conn);
      },
      err => {
        clearConnectKeepAlive();
        if (this.connectPromise === promise) {
          this.connectPromise = null;
          this.connectReject = null;
        }
        const wasConnected = this.state === "connected";
        this.connection = null;
        for (const state of this.channels.values()) {
          state.subscribed = false;
          state.listeningPromise = null;
        }
        const wrapped = err ? wrapPostgresError(err) : this.adapter.connectionClosedError();
        const pending = Array.from(this.pendingQueries);
        this.pendingQueries.clear();
        for (const fail of pending) {
          fail(wrapped);
        }

        if (didConnect) {
          const connectionInfo = this.adapter.connectionInfo;
          if (connectionInfo && Object.hasOwn(connectionInfo, "onclose") && connectionInfo.onclose) {
            try {
              runWithAsyncContext(this.adapter.callbackAsyncContext, connectionInfo.onclose, connectionInfo, wrapped);
            } catch (e) {
              reportError(e);
            }
          }
        }

        if (this.state === "closed" || this.adapter.closed) {
          const resolvers = this.closeResolvers.splice(0);
          for (const r of resolvers) r();
          return;
        }

        this.state = "disconnected";
        if (!wasConnected) {
          reject(wrapped);
        }

        if (this.channels.size === 0) {
          return;
        }
        if (this.retryTimer) {
          clearTimeout(this.retryTimer);
        }
        const delay = Math.min(20 * 2 ** ++this.reconnectAttempts, 1000);
        this.retryTimer = setTimeout(() => {
          this.retryTimer = null;
          this.#reconnect();
        }, delay);
      },
      { saslprep: this.adapter.saslprep ?? false },
      this.adapter.connectionInfo,
    ).catch(e => {
      clearConnectKeepAlive();
      if (this.connectPromise === promise) {
        this.connectPromise = null;
        this.connectReject = null;
      }
      this.state = "disconnected";
      reject(wrapPostgresError(e));
    });

    return promise;
  }

  #exec(conn: $ZigGeneratedClasses.PostgresSQLConnection, sql: string): Promise<void> {
    const { promise, resolve, reject } = Promise.withResolvers<void>();
    const fail = (err: Error) => reject(err);
    this.pendingQueries.add(fail);
    const queryHandle = createPostgresQuery(sql, [], new SQLResultArray(), undefined, false, true);
    const queryObj: any = {
      [_handle]: queryHandle,
      [_results]: undefined,
      resolve: () => {
        this.pendingQueries.delete(fail);
        resolve();
      },
      reject: (err: any) => {
        this.pendingQueries.delete(fail);
        reject(wrapPostgresError(err));
      },
    };
    conn.queries ??= [];
    conn.queries.push(queryObj);
    try {
      queryHandle.run(conn, queryObj);
    } catch (err) {
      this.pendingQueries.delete(fail);
      reject(wrapPostgresError(err));
    }
    return promise;
  }

  #handleNotify(channel: string, payload: string) {
    const state = this.channels.get(channel);
    if (!state) return;
    for (const entry of Array.from(state.entries)) {
      if (entry.removed) continue;
      try {
        entry.onnotify(payload);
      } catch (err) {
        reportError(err);
      }
    }
  }

  async #reconnect() {
    if (this.state === "closed" || this.adapter.closed || this.channels.size === 0) return;
    let needsRetry = false;
    try {
      const conn = await this.#ensureConnected();
      for (const [channel, state] of Array.from(this.channels.entries())) {
        if (state.entries.size === 0 || this.state !== "connected" || this.connection !== conn) return;
        if (!state.subscribed) {
          try {
            await this.#exec(conn, "LISTEN " + escapeChannel(channel));
          } catch (err: any) {
            console.warn(`bun:sql LISTEN ${escapeChannel(channel)} failed, retrying: ${err?.message ?? err}`);
            needsRetry = true;
            continue;
          }
          state.subscribed = true;
          for (const entry of Array.from(state.entries)) {
            if (!entry.removed && entry.onlisten) {
              try {
                entry.onlisten();
              } catch (err) {
                reportError(err);
              }
            }
          }
        }
      }
    } catch (err: any) {
      console.warn(`bun:sql LISTEN reconnect failed: ${err?.message ?? err}`);
      needsRetry = true;
    }
    if (needsRetry && this.state !== "closed" && !this.adapter.closed && this.channels.size > 0 && !this.retryTimer) {
      const delay = Math.min(20 * 2 ** ++this.reconnectAttempts, 1000);
      this.retryTimer = setTimeout(() => {
        this.retryTimer = null;
        this.#reconnect();
      }, delay);
    }
  }

  async listen(
    channel: string,
    onnotify: (payload: string) => void,
    onlisten?: () => void,
  ): Promise<Bun.SQL.ListenSubscription> {
    if (this.state === "closed" || this.adapter.closed) {
      throw this.adapter.connectionClosedError();
    }
    let state = this.channels.get(channel);
    if (!state) {
      state = { entries: new Set(), listeningPromise: null, subscribed: false };
      this.channels.set(channel, state);
    }
    const entry: ListenerEntry = { channel, onnotify, onlisten, removed: false };
    state.entries.add(entry);
    if (this.connection && this.state === "connected") {
      this.connection.ref();
    }

    const sub: Bun.SQL.ListenSubscription = {
      channel,
      unlisten: () => this.#unlisten(entry),
      [Symbol.asyncDispose]: () => this.#unlisten(entry),
    };

    try {
      if (state.subscribed && this.state === "connected") {
        if (onlisten) {
          try {
            onlisten();
          } catch (err) {
            reportError(err);
          }
        }
        return sub;
      }

      const conn = await this.#ensureConnected();
      if (this.state === "closed" || this.adapter.closed) {
        throw this.adapter.connectionClosedError();
      }
      if (entry.removed) return sub;

      if (!state.subscribed) {
        if (!state.listeningPromise) {
          state.listeningPromise = this.#exec(conn, "LISTEN " + escapeChannel(channel)).then(
            () => {
              state!.subscribed = true;
              state!.listeningPromise = null;
            },
            err => {
              state!.listeningPromise = null;
              throw err;
            },
          );
        }
        await state.listeningPromise;
      }

      if (!entry.removed && onlisten) {
        try {
          onlisten();
        } catch (err) {
          reportError(err);
        }
      }
      return sub;
    } catch (err) {
      entry.removed = true;
      state.entries.delete(entry);
      if (state.entries.size === 0) {
        this.channels.delete(channel);
        if (this.channels.size === 0 && this.connection) {
          const conn = this.connection;
          this.connection = null;
          this.state = "disconnected";
          conn.unref();
          conn.close();
        }
      }
      throw err;
    }
  }

  async #unlisten(entry: ListenerEntry): Promise<void> {
    if (entry.removed) return;
    entry.removed = true;
    const state = this.channels.get(entry.channel);
    if (!state) return;
    state.entries.delete(entry);
    if (state.entries.size > 0) return;

    this.channels.delete(entry.channel);
    const wasSubscribed = state.subscribed;
    if (this.channels.size > 0 && this.state === "connected" && this.connection && wasSubscribed) {
      try {
        await this.#exec(this.connection, "UNLISTEN " + escapeChannel(entry.channel));
      } catch {}
    }

    if (this.channels.size === 0 && this.connection) {
      const conn = this.connection;
      this.connection = null;
      this.state = "disconnected";
      conn.unref();
      conn.close();
    }
  }

  close(err: Error): Promise<void> {
    if (this.retryTimer) {
      clearTimeout(this.retryTimer);
      this.retryTimer = null;
    }
    this.state = "closed";
    const pending = Array.from(this.pendingQueries);
    this.pendingQueries.clear();
    for (const fail of pending) {
      fail(err);
    }
    for (const state of this.channels.values()) {
      for (const entry of state.entries) {
        entry.removed = true;
      }
    }
    this.channels.clear();
    if (!this.connection) {
      if (this.connectKeepAlive) {
        clearInterval(this.connectKeepAlive);
        this.connectKeepAlive = null;
      }
      if (this.connectReject) {
        const rejectConnect = this.connectReject;
        this.connectPromise = null;
        this.connectReject = null;
        rejectConnect(err);
      }
      return Promise.resolve();
    }
    const { promise, resolve } = Promise.withResolvers<void>();
    this.closeResolvers.push(resolve);
    const conn = this.connection;
    conn.unref();
    conn.close();
    return promise;
  }
}

class PostgresAdapter
  extends SQLDialect
  implements
    DatabaseAdapter<
      PooledPostgresConnection,
      $ZigGeneratedClasses.PostgresSQLConnection,
      $ZigGeneratedClasses.PostgresSQLQuery
    >
{
  public readonly connectionInfo: Bun.SQL.__internal.DefinedPostgresOrMySQLOptions;
  public readonly supportsReservedConnections = true;

  public readonly connections: PooledPostgresConnection[];
  public readonly readyConnections: Set<PooledPostgresConnection>;

  public waitingQueue: Array<(err: Error | null, result: any) => void> = [];
  public reservedQueue: Array<(err: Error | null, result: any) => void> = [];

  public poolStarted: boolean = false;
  public closed: boolean = false;
  public totalQueries: number = 0;
  public onAllQueriesFinished: (() => void) | null = null;
  public saslprep: boolean | undefined = undefined;
  #dialsHeld: boolean = false;
  #most = 0;
  #refusedAt = -Infinity;
  #tries = 0;
  public readonly callbackAsyncContext: any;

  copyStream(query: Query<any, any>, writable: boolean) {
    return writable
      ? new WritableStream(new CopySink(query))
      : new ReadableStream(new CopySource(query), new ByteLengthQueuingStrategy({ highWaterMark: 64 * 1024 }));
  }

  constructor(connectionInfo: Bun.SQL.__internal.DefinedPostgresOrMySQLOptions) {
    super();
    this.connectionInfo = connectionInfo;
    this.connections = new Array(connectionInfo.max);
    this.readyConnections = new Set();
    this.callbackAsyncContext =
      connectionInfo?.onconnect || connectionInfo?.onclose ? $getInternalField($asyncContext, 0) : undefined;
  }

  placeholder(index: number): string {
    return "$" + index;
  }

  error(code: string, message: string): Error {
    return new PostgresError(message, { code: `ERR_POSTGRES_${code}` });
  }

  escapeIdentifier(str: string) {
    return '"' + str.replaceAll('"', '""').replaceAll(".", '"."') + '"';
  }

  cancelConnect(onConnected: OnConnected<PooledPostgresConnection>): boolean {
    let idx = this.waitingQueue.indexOf(onConnected as any);
    if (idx !== -1) {
      this.waitingQueue.splice(idx, 1);
      return true;
    }
    idx = this.reservedQueue.indexOf(onConnected as any);
    if (idx !== -1) {
      this.reservedQueue.splice(idx, 1);
      return true;
    }
    return false;
  }

  getConnectionForQuery(pooledConnection: PooledPostgresConnection) {
    if (!pooledConnection.connection) {
      throw this.connectionClosedError();
    }
    return pooledConnection.connection;
  }

  attachConnectionCloseHandler(connection: PooledPostgresConnection, handler: (err: Error) => void): void {
    // PostgreSQL pooled connections support onClose handlers
    if (connection.onClose) {
      connection.onClose(handler as () => void);
    }
  }

  detachConnectionCloseHandler(connection: PooledPostgresConnection, handler: (err: Error) => void): void {
    // PostgreSQL pooled connections track queries
    if (connection.queries) {
      connection.queries.delete(handler as () => void);
    }
  }

  getFinishDistributedSQL(commit: boolean, name: string): string {
    return commit ? this.getCommitDistributedSQL(name) : this.getRollbackDistributedSQL(name);
  }

  #listener: PostgresListener | null = null;

  listen(channel: string, onnotify: (payload: string) => void, onlisten?: () => void): Promise<unknown> {
    if (this.closed) {
      return Promise.$reject(this.connectionClosedError());
    }
    this.#listener ??= new PostgresListener(this);
    return this.#listener.listen(channel, onnotify, onlisten);
  }

  array(values: any[], typeNameOrID?: number | ArrayType): SQLArrayParameter {
    const arrayType = getArrayType(typeNameOrID);
    return new SQLArrayParameter(serializeArray(values, arrayType), arrayType);
  }

  getTransactionCommands(options?: string): import("./shared").TransactionCommands {
    let BEGIN = "BEGIN";
    if (options) {
      const validation = this.validateTransactionOptions(options);
      if (!validation.valid) {
        throw new Error(validation.error);
      }
      BEGIN = `BEGIN ${options}`;
    }

    return {
      BEGIN,
      COMMIT: "COMMIT",
      ROLLBACK: "ROLLBACK",
      SAVEPOINT: "SAVEPOINT",
      RELEASE_SAVEPOINT: "RELEASE SAVEPOINT",
      ROLLBACK_TO_SAVEPOINT: "ROLLBACK TO SAVEPOINT",
    } as import("./shared").TransactionCommands;
  }

  getDistributedTransactionCommands(name: string): import("./shared").TransactionCommands | null {
    const validation = this.validateDistributedTransactionName(name);
    if (!validation.valid) {
      throw new Error(validation.error);
    }

    return {
      BEGIN: "BEGIN",
      COMMIT: `PREPARE TRANSACTION '${name}'`,
      ROLLBACK: "ROLLBACK",
      SAVEPOINT: "SAVEPOINT",
      RELEASE_SAVEPOINT: "RELEASE SAVEPOINT",
      ROLLBACK_TO_SAVEPOINT: "ROLLBACK TO SAVEPOINT",
      BEFORE_COMMIT_OR_ROLLBACK: null,
    } as unknown as import("./shared").TransactionCommands;
  }

  validateTransactionOptions(options: string): { valid: boolean; error?: string } {
    // The string is interpolated into `BEGIN ${options}`, so refuse anything that
    // could terminate the statement or start a new one.
    if (!/^[A-Za-z ,]*$/.test(options)) {
      return {
        valid: false,
        error: "Transaction options can only contain letters, spaces, and commas.",
      };
    }
    return { valid: true };
  }

  validateDistributedTransactionName(name: string): { valid: boolean; error?: string } {
    if (typeof name !== "string") {
      return {
        valid: false,
        error: "Distributed transaction name must be a string.",
      };
    }
    if (name.indexOf("'") !== -1) {
      return {
        valid: false,
        error: "Distributed transaction name cannot contain single quotes.",
      };
    }
    return { valid: true };
  }

  getCommitDistributedSQL(name: string): string {
    const validation = this.validateDistributedTransactionName(name);
    if (!validation.valid) {
      throw new Error(validation.error);
    }
    return `COMMIT PREPARED '${name}'`;
  }

  getRollbackDistributedSQL(name: string): string {
    const validation = this.validateDistributedTransactionName(name);
    if (!validation.valid) {
      throw new Error(validation.error);
    }
    return `ROLLBACK PREPARED '${name}'`;
  }

  createQueryHandle(sql: string, values: unknown[], flags: number) {
    if (!(flags & SQLQueryFlags.allowUnsafeTransaction)) {
      if (this.connectionInfo.max !== 1) {
        if (isUnsafeTransactionStart(sql)) {
          throw new PostgresError("Only use sql.begin, sql.reserved or max: 1", {
            code: "ERR_POSTGRES_UNSAFE_TRANSACTION",
          });
        }
      }
    }

    return createPostgresQuery(
      sql,
      values,
      new SQLResultArray(),
      undefined,
      !!(flags & SQLQueryFlags.bigint),
      !!(flags & SQLQueryFlags.simple),
    );
  }

  maxDistribution() {
    if (!this.waitingQueue.length) return 0;
    const result = Math.ceil((this.waitingQueue.length + this.totalQueries) / this.connections.length);
    return result ? result : 1;
  }

  flushConcurrentQueries() {
    const maxDistribution = this.maxDistribution();
    if (maxDistribution === 0) {
      return;
    }

    while (true) {
      const nonReservedConnections = Array.from(this.readyConnections || []).filter(
        c =>
          !(c.flags & (PooledConnectionFlags.preReserved | PooledConnectionFlags.reserved)) &&
          c.queryCount < maxDistribution,
      );
      if (nonReservedConnections.length === 0) {
        return;
      }
      const orderedConnections = nonReservedConnections.sort((a, b) => a.queryCount - b.queryCount);
      for (const connection of orderedConnections) {
        const pending = this.waitingQueue.shift();
        if (!pending) {
          return;
        }
        connection.queryCount++;
        this.totalQueries++;
        pending(null, connection);
      }
    }
  }

  #counts(): { live: number; connecting: number } {
    let live = 0;
    let connecting = 0;
    const connections = this.connections;
    for (let i = 0; i < connections.length; i++) {
      const state = connections[i]?.state;
      if (state === PooledConnectionState.connected) {
        live++;
      } else if (state !== PooledConnectionState.closed) {
        live++;
        connecting++;
      }
    }
    return { live, connecting };
  }

  #dialForQueued() {
    if (this.waitingQueue.length !== 0 || this.reservedQueue.length !== 0) {
      this.#dial(this.readyConnections.size === 0);
    }
  }

  #dial(start: boolean) {
    if (this.closed || !this.poolStarted) return;
    const waiting = this.waitingQueue.length + this.reservedQueue.length;
    if (waiting === 0) return;
    const connections = this.connections;
    let { live, connecting } = this.#counts();
    const pause = Math.min(20 * 2 ** this.#tries, 1000);
    const limit = start ? 0 : this.#most + (performance.now() - this.#refusedAt < pause ? 0 : 1);
    for (let i = 0; i < connections.length; i++) {
      if (live >= this.connectionInfo.max || this.closed) break;
      if (!start && (live >= limit || connecting >= waiting)) break;
      const connection = connections[i];
      if (connection?.state !== PooledConnectionState.closed) continue;
      if (connection.retry()) {
        live++;
        connecting++;
        if (!start && live > this.#most) {
          this.#tries++;
        }
      }
    }
  }

  recordConnectionOpened() {
    const { live, connecting } = this.#counts();
    this.#most = Math.max(this.#most, live - connecting);
    this.#tries = 0;
    this.#refusedAt = -Infinity;
  }

  dialAfterOpen() {
    // One more connection, not a start: a reservation that just took this one leaves nothing ready.
    if (this.waitingQueue.length !== 0 || this.reservedQueue.length !== 0) {
      this.#dial(false);
    }
  }

  #dialRest() {
    if (this.closed) {
      return;
    }
    const pollSize = this.connections.length;
    for (let i = 0; i < pollSize; i++) {
      const connection = this.connections[i];
      if (!connection) {
        this.connections[i] = new PooledPostgresConnection(this.connectionInfo, this);
      } else if (connection.state === PooledConnectionState.closed) {
        connection.retry();
      }
    }
  }

  release(connection: PooledPostgresConnection, connectingEvent: boolean = false, established: boolean = false) {
    if (!connectingEvent) {
      if (connection.queryCount > 0) {
        connection.queryCount--;
        this.totalQueries = Math.max(0, this.totalQueries - 1);
      }
    }
    const currentQueryCount = connection.queryCount;
    const wasReserved = (connection.flags & PooledConnectionFlags.reserved) !== 0;
    if (currentQueryCount == 0) {
      connection.flags &= ~PooledConnectionFlags.reserved;
      connection.flags &= ~PooledConnectionFlags.preReserved;
    }
    if (this.onAllQueriesFinished) {
      // we are waiting for all queries to finish, lets check if we can call it
      if (!this.hasPendingQueries()) {
        this.onAllQueriesFinished();
      }
    }

    if (connection.state !== PooledConnectionState.connected) {
      if (!connectingEvent) {
        return;
      }
      // connection is not ready
      if (connection.storedError) {
        if (!established) {
          const { live, connecting } = this.#counts();
          this.#most = live - connecting;
          this.#refusedAt = performance.now();
        } else if (!this.closed && (this.waitingQueue.length > 0 || this.reservedQueue.length > 0)) {
          this.#dialForQueued();
        }

        // this connection got a error but maybe we can wait for another
        if (this.hasConnectionsAvailable()) {
          return;
        }

        if (
          established &&
          !this.closed &&
          (this.waitingQueue.length > 0 || this.reservedQueue.length > 0) &&
          connection.retry()
        ) {
          return;
        }

        this.#dialsHeld = false;
        const waitingQueue = this.waitingQueue;
        const reservedQueue = this.reservedQueue;

        this.waitingQueue = [];
        this.reservedQueue = [];
        // we have no connections available so lets fails
        for (const pending of waitingQueue) {
          pending(connection.storedError, connection);
        }
        for (const pending of reservedQueue) {
          pending(connection.storedError, connection);
        }
        if (this.onAllQueriesFinished && !this.hasPendingQueries()) {
          this.onAllQueriesFinished();
        }
      }
      return;
    }

    if (this.#dialsHeld) {
      this.#dialsHeld = false;
      this.#dialRest();
    }

    if (connection.flags & PooledConnectionFlags.reserved) {
      return;
    }

    if ((wasReserved || this.connectionInfo.max !== 1) && connection.connection?.inTransaction) {
      this.readyConnections.delete(connection);
      if (currentQueryCount === 0) {
        connection.close();
      }
      return;
    }

    if (currentQueryCount == 0) {
      // ok we can actually bind reserved queries to it
      const pendingReserved = this.reservedQueue.shift();
      if (pendingReserved) {
        connection.flags |= PooledConnectionFlags.reserved;
        connection.queryCount++;
        this.totalQueries++;
        this.readyConnections.delete(connection);
        // we have a connection waiting for a reserved connection lets prioritize it
        pendingReserved(connection.storedError, connection);
        // the reservation may have been draining a different connection
        this.#dropExcessPreReservations();
        return;
      }
    }
    this.readyConnections.add(connection);
    this.flushConcurrentQueries();
  }

  #dropExcessPreReservations() {
    const preReserved: PooledPostgresConnection[] = [];
    const pollSize = this.connections.length;
    for (let i = 0; i < pollSize; i++) {
      const connection = this.connections[i];
      if (connection && connection.flags & PooledConnectionFlags.preReserved) {
        preReserved.push(connection);
      }
    }
    const excess = preReserved.length - this.reservedQueue.length;
    if (excess <= 0) {
      return;
    }
    preReserved.sort((a, b) => b.queryCount - a.queryCount);
    for (let i = 0; i < excess; i++) {
      preReserved[i].flags &= ~PooledConnectionFlags.preReserved;
    }
    this.flushConcurrentQueries();
  }

  hasConnectionsAvailable() {
    if (this.readyConnections?.size > 0) return true;
    if (this.poolStarted) {
      const pollSize = this.connections.length;
      for (let i = 0; i < pollSize; i++) {
        const connection = this.connections[i];
        if (connection && connection.state !== PooledConnectionState.closed) {
          // some connection is connecting or connected
          return true;
        }
      }
    }
    return false;
  }

  hasPendingQueries() {
    if (this.waitingQueue.length > 0 || this.reservedQueue.length > 0) return true;
    if (this.poolStarted) {
      return this.totalQueries > 0;
    }
    return false;
  }
  isConnected() {
    if (this.readyConnections?.size > 0) {
      return true;
    }
    if (this.poolStarted) {
      const pollSize = this.connections.length;
      for (let i = 0; i < pollSize; i++) {
        const connection = this.connections[i];
        if (connection?.state === PooledConnectionState.connected) {
          return true;
        }
      }
    }
    return false;
  }
  flush() {
    if (this.closed) {
      return;
    }
    if (this.poolStarted) {
      const pollSize = this.connections.length;
      for (let i = 0; i < pollSize; i++) {
        const connection = this.connections[i];
        if (connection?.state === PooledConnectionState.connected) {
          connection.connection?.flush();
        }
      }
    }
  }

  async #close() {
    let pending;
    while ((pending = this.waitingQueue.shift())) {
      pending(this.connectionClosedError(), null);
    }
    while (this.reservedQueue.length > 0) {
      const pendingReserved = this.reservedQueue.shift();
      if (pendingReserved) {
        pendingReserved(this.connectionClosedError(), null);
      }
    }

    const promises: Array<Promise<any>> = [];

    this.#dialsHeld = false;
    if (this.poolStarted) {
      this.poolStarted = false;
      const pollSize = this.connections.length;
      for (let i = 0; i < pollSize; i++) {
        const connection = this.connections[i];
        switch (connection?.state) {
          case PooledConnectionState.pending:
            {
              const { promise, resolve } = Promise.withResolvers();
              connection.onFinish = resolve;
              promises.push(promise);
              if (connection.retryTimer !== null) {
                connection.cancelRetry(this.connectionClosedError());
              } else if (connection.connection) {
                connection.connection.close();
              } else {
                connection.cancelRetry(this.connectionClosedError());
              }
            }
            break;

          case PooledConnectionState.connected:
            {
              const { promise, resolve } = Promise.withResolvers();
              connection.onFinish = resolve;
              promises.push(promise);
              connection.connection?.close();
            }
            break;
        }
        // clean connection reference
        // @ts-ignore
        this.connections[i] = null;
      }
    }

    if (this.#listener) {
      promises.push(this.#listener.close(this.connectionClosedError()));
      this.#listener = null;
    }
    this.readyConnections.clear();
    this.waitingQueue.length = 0;
    return Promise.all(promises);
  }

  async close(options?: { timeout?: number }): Promise<void> {
    if (this.closed) {
      return;
    }

    let timeout = options?.timeout;
    if (timeout !== undefined) {
      timeout = Number(timeout);
      if (timeout > 2 ** 31 || timeout < 0 || timeout !== timeout) {
        throw $ERR_INVALID_ARG_VALUE("options.timeout", timeout, "must be a non-negative integer less than 2^31");
      }

      this.closed = true;
      if (timeout === 0 || !this.hasPendingQueries()) {
        // close immediately
        await this.#close();
        return;
      }

      const { promise, resolve } = Promise.withResolvers<void>();
      const timer = setTimeout(() => {
        // timeout is reached, lets close and probably fail some queries
        this.#close().finally(resolve);
      }, timeout * 1000);
      timer.unref(); // dont block the event loop

      this.onAllQueriesFinished = () => {
        clearTimeout(timer);
        // everything is closed, lets close the pool
        this.#close().finally(resolve);
      };

      return promise;
    } else {
      this.closed = true;
      if (!this.hasPendingQueries()) {
        // close immediately
        await this.#close();
        return;
      }

      // gracefully close the pool
      const { promise, resolve } = Promise.withResolvers<void>();

      this.onAllQueriesFinished = () => {
        // everything is closed, lets close the pool
        this.#close().finally(resolve);
      };

      return promise;
    }
  }

  /**
   * @param {function} onConnected - The callback function to be called when the connection is established.
   * @param {boolean} reserved - Whether the connection is reserved, if is reserved the connection will not be released until release is called, if not release will only decrement the queryCount counter
   */
  connect(onConnected: (err: Error | null, result: any) => void, reserved: boolean = false) {
    if (this.closed) {
      return onConnected(this.connectionClosedError(), null);
    }

    if (!this.readyConnections || this.readyConnections.size === 0) {
      // no connection ready lets make some
      let retry_in_progress = false;
      let all_closed = true;
      let storedError: Error | null = null;

      if (this.poolStarted) {
        // we already started the pool
        // lets check if some connection is available to retry
        const pollSize = this.connections.length;
        for (let i = 0; i < pollSize; i++) {
          const connection = this.connections[i];
          // we need a new connection and we have some connections that can retry
          if (!connection || connection.state === PooledConnectionState.closed) {
            if (!this.#dialsHeld) {
              if (!connection) {
                const newConnection = new PooledPostgresConnection(this.connectionInfo, this);
                this.connections[i] = newConnection;
                if (newConnection.otherPassword === true && this.saslprep === undefined) {
                  this.#dialsHeld = true;
                }
                if (!retry_in_progress) {
                  retry_in_progress = true;
                  if (reserved) {
                    this.reservedQueue.push(onConnected);
                  } else {
                    this.waitingQueue.push(onConnected);
                  }
                }
              } else if (connection.retry()) {
                if (connection.otherPassword === true && this.saslprep === undefined) {
                  this.#dialsHeld = true;
                }
                // lets wait for connection to be released
                if (!retry_in_progress) {
                  // avoid adding to the queue twice, we wanna to retry every available pool connection
                  retry_in_progress = true;
                  if (reserved) {
                    // we are not sure what connection will be available so we dont pre reserve
                    this.reservedQueue.push(onConnected);
                  } else {
                    this.waitingQueue.push(onConnected);
                  }
                }
              } else {
                // we have some error, lets grab it and fail if unable to start a connection
                storedError = connection.storedError;
              }
            }
          } else {
            // we have some pending or open connections
            all_closed = false;
          }
        }
        if (!all_closed && !retry_in_progress) {
          // is possible to connect because we have some working connections, or we are just without network for some reason
          // wait for connection to be released or fail
          if (reserved) {
            // we are not sure what connection will be available so we dont pre reserve
            this.reservedQueue.push(onConnected);
          } else {
            this.waitingQueue.push(onConnected);
          }
        } else if (!retry_in_progress) {
          // impossible to connect or retry
          onConnected(storedError ?? this.connectionClosedError(), null);
        }
        return;
      }
      // we never started the pool, lets start it
      if (reserved) {
        this.reservedQueue.push(onConnected);
      } else {
        this.waitingQueue.push(onConnected);
      }
      this.poolStarted = true;
      const pollSize = this.connections.length;
      // pool is always at least 1 connection
      const firstConnection = new PooledPostgresConnection(this.connectionInfo, this);
      this.connections[0] = firstConnection;
      if (reserved) {
        firstConnection.flags |= PooledConnectionFlags.preReserved; // lets pre reserve the first connection
      }
      if (firstConnection.otherPassword === true && this.saslprep === undefined) {
        this.#dialsHeld = true;
      } else {
        for (let i = 1; i < pollSize; i++) {
          this.connections[i] = new PooledPostgresConnection(this.connectionInfo, this);
        }
      }
      return;
    }
    if (reserved) {
      let connectionWithLeastQueries: PooledPostgresConnection | null = null;
      let leastQueries = Infinity;
      for (const connection of this.readyConnections || []) {
        if (connection.flags & PooledConnectionFlags.preReserved || connection.flags & PooledConnectionFlags.reserved)
          continue;
        const queryCount = connection.queryCount;
        if (queryCount > 0) {
          if (queryCount < leastQueries) {
            leastQueries = queryCount;
            connectionWithLeastQueries = connection;
          }
          continue;
        }
        connection.flags |= PooledConnectionFlags.reserved;
        connection.queryCount++;
        this.totalQueries++;
        this.readyConnections?.delete(connection);
        onConnected(null, connection);
        return;
      }

      if (connectionWithLeastQueries) {
        // lets mark the connection with the least queries as preReserved if any
        connectionWithLeastQueries.flags |= PooledConnectionFlags.preReserved;
      }

      // no connection available to be reserved lets wait for a connection to be released
      this.reservedQueue.push(onConnected);
      this.#dialForQueued();
    } else {
      this.waitingQueue.push(onConnected);
      this.flushConcurrentQueries();
      this.#dialForQueued();
    }
  }

}

type CopyHandle = $ZigGeneratedClasses.PostgresSQLQuery;

function noop() {}

function notACopyError(method: string, direction: string) {
  return new PostgresError(`${method} needs a COPY ... ${direction} statement`, {
    code: "ERR_POSTGRES_COPY_NOT_SUPPORTED",
  });
}

class CopySource {
  query: Query<any, any>;
  handle: CopyHandle | null = null;
  started = false;
  controller: ReadableStreamDefaultController<Uint8Array> | null = null;

  constructor(query: Query<any, any>) {
    this.query = query;
    query[_copy] = this;
  }

  attach(handle: CopyHandle) {
    this.handle = handle;
    handle.setCopy(onCopyOut.bind(this), false);
  }

  start(controller: ReadableStreamDefaultController<Uint8Array>) {
    this.controller = controller;
    const query = this.query;
    query.$then(onCopyOutEnd.bind(this), onCopyOutError.bind(this));
    query.execute();
  }

  pull() {
    this.handle?.copyResume();
  }

  cancel() {
    this.controller = null;
    this.query.cancel();
  }

  abandon(why: string) {
    this.query.reject(new PostgresError("COPY to stdout failed: " + why, { code: "ERR_POSTGRES_QUERY_CANCELLED" }));
    this.query.cancel();
  }
}

function onCopyOut(this: CopySource, chunk: Uint8Array | undefined) {
  if (chunk === undefined) {
    return (this.started = true);
  }
  const controller = this.controller;
  if (controller === null) {
    return true;
  }
  controller.enqueue(chunk);
  return controller.desiredSize! > 0;
}

function onCopyOutEnd(this: CopySource) {
  const controller = this.controller;
  if (controller === null) {
    return;
  }
  if (this.started) {
    controller.close();
  } else {
    controller.error(notACopyError("readable()", "TO STDOUT"));
  }
}

function onCopyOutError(this: CopySource, err: unknown) {
  const controller = this.controller;
  if (controller !== null) {
    this.controller = null;
    controller.error(err);
  }
}

class CopySink {
  query: Query<any, any>;
  handle: CopyHandle | null = null;
  controller: WritableStreamDefaultController | null = null;
  waiting: Promise<void> | null = null;
  failure: string | null = null;

  constructor(query: Query<any, any>) {
    this.query = query;
    query[_copy] = this;
  }

  attach(handle: CopyHandle) {
    this.handle = handle;
    handle.setCopy(onCopyIn.bind(this), true);
  }

  abandon(why: string) {
    this.failure ??= why;
    this.handle?.copyFail(why);
  }

  start(controller: WritableStreamDefaultController) {
    this.controller = controller;
    const query = this.query;
    query.$then(onCopyInEnd.bind(this), onCopyInError.bind(this));
    const waiting = (this.waiting = $newPromise<void>());
    query.execute();
    return waiting;
  }

  write(chunk: string | ArrayBufferView | ArrayBufferLike) {
    try {
      if (this.handle!.copyWrite(chunk)) {
        return;
      }
    } catch (err) {
      this.abort(err);
      throw err;
    }
    return (this.waiting = $newPromise<void>());
  }

  close() {
    this.handle!.copyDone();
    return this.query;
  }

  abort(reason: unknown) {
    let message = "aborted";
    try {
      if (reason !== undefined) message = String(reason);
    } catch {}
    this.abandon(message);
    return this.query.$then(noop, noop);
  }
}

function onCopyIn(this: CopySink) {
  const failure = this.failure;
  if (failure !== null) {
    return this.handle!.copyFail(failure);
  }
  const waiting = this.waiting;
  if (waiting !== null) {
    this.waiting = null;
    $resolvePromise(waiting, undefined);
  }
}

function onCopyInEnd(this: CopySink) {
  const waiting = this.waiting;
  if (waiting !== null) {
    this.waiting = null;
    $rejectPromise(waiting, notACopyError("writable()", "FROM STDIN"));
  }
}

function onCopyInError(this: CopySink, err: unknown) {
  const waiting = this.waiting;
  if (waiting !== null) {
    this.waiting = null;
    $rejectPromise(waiting, err);
  } else {
    this.controller!.error(err);
  }
}

export default {
  PostgresAdapter,
};
