import type { MySQLErrorOptions } from "internal/sql/errors";
import type { SSLMode } from "./options";
import type { Query } from "./query";
import type { ArrayType, DatabaseAdapter, OnConnected, SQLArrayParameter, SQLHelper } from "./shared";
const { SQLDialect, SQLResultArray, isUnsafeTransactionStart } = require("internal/sql/shared") as typeof import("./shared").default;
const {
  SQLQueryFlags,
  symbols: { _results, _handle },
} = require("internal/sql/query");
const { MySQLError } = require("internal/sql/errors");
const { describeAddress } = require("internal/sql/options");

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

const {
  createConnection: createMySQLConnection,
  createQuery: createMySQLQuery,
  init: initMySQL,
} = $zig("mysql.zig", "createBinding") as MySQLDotZig;

function wrapError(error: Error | (MySQLErrorOptions & { message: string })) {
  if (Error.isError(error)) {
    return error;
  }
  return new MySQLError(error.message, error);
}
initMySQL(
  function onResolveMySQLQuery(query, result, commandTag, count, queries, is_last, last_insert_rowid, affected_rows) {
    $assert(result instanceof SQLResultArray, "Invalid result array");

    result.count = count || 0;
    result.lastInsertRowid = last_insert_rowid;
    result.affectedRows = affected_rows || 0;

    // CALL <proc>() and multi-statement strings can yield several result sets.
    // Accumulate until the server clears SERVER_MORE_RESULTS_EXISTS (is_last).
    const lastResult = query[_results];
    if (!lastResult) {
      query[_results] = result;
    } else if (lastResult instanceof SQLResultArray) {
      query[_results] = [lastResult, result];
    } else {
      lastResult.push(result);
    }

    if (!is_last) {
      // The Zig side swaps the pending value out for js_undefined before
      // invoking this callback; re-prime so the follow-up result set lands in
      // a fresh array.
      query[_handle].setPendingValue(new SQLResultArray());
      return;
    }

    if (queries) {
      const queriesIndex = queries.indexOf(query);
      if (queriesIndex !== -1) {
        queries.splice(queriesIndex, 1);
      }
    }
    try {
      query.resolve(query[_results]);
    } catch {}
  },

  function onRejectMySQLQuery(query: Query<any, any>, reject: Error | MySQLErrorOptions, queries: Query<any, any>[]) {
    reject = wrapError(reject);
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

export interface MySQLDotZig {
  init: (
    onResolveQuery: (
      query: Query<any, any>,
      result: SQLResultArray,
      commandTag: string,
      count: number,
      queries: any,
      is_last: boolean,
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
    onConnected: (err: Error | null, connection: $ZigGeneratedClasses.MySQLConnection) => void,
    onDisconnected: (err: Error | null, connection: $ZigGeneratedClasses.MySQLConnection) => void,
    idleTimeout: number,
    connectionTimeout: number,
    maxLifetime: number,
    useUnnamedPreparedStatements: boolean,
  ) => $ZigGeneratedClasses.MySQLConnection;
  createQuery: (
    sql: string,
    values: unknown[],
    pendingValue: SQLResultArray,
    columns: string[] | undefined,
    bigint: boolean,
    simple: boolean,
  ) => $ZigGeneratedClasses.MySQLQuery;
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
      case "any":
      case "all":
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

function onQueryFinish(this: PooledMySQLConnection, onClose: (err: Error) => void) {
  this.queries.delete(onClose);
  this.adapter.release(this);
}

function closeNT(onClose: (err: Error) => void, err: Error | null) {
  onClose(err as Error);
}
class PooledMySQLConnection {
  private static async createConnection(
    options: Bun.SQL.__internal.DefinedPostgresOrMySQLOptions,
    onConnected: (err: Error | null, connection: $ZigGeneratedClasses.MySQLConnection) => void,
    onClose: (err: Error | null) => void,
    isClosed?: () => boolean,
  ): Promise<$ZigGeneratedClasses.MySQLConnection | null> {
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
      allowPublicKeyRetrieval = false,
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

      let connected = false;
      const nativeOnConnected = (err: Error | null, conn: $ZigGeneratedClasses.MySQLConnection) => {
        if (err) {
          if ((err as any).code === "ERR_MYSQL_CONNECTION_REFUSED") {
            err.message = `Failed to connect to ${describeAddress(options)}`;
          }
        } else {
          connected = true;
        }
        onConnected(err, conn);
      };
      const nativeOnClose = (err: Error | null) => {
        if (!connected && err && (err as any).code === "ERR_MYSQL_CONNECTION_REFUSED") {
          err.message = `Failed to connect to ${describeAddress(options)}`;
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

      return createMySQLConnection(
        hostname,
        Number(port),
        username || "",
        password || "",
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
        !!allowPublicKeyRetrieval,
      );
    } catch (e) {
      process.nextTick(closeNT, onClose, e);
      return null;
    }
  }

  adapter: MySQLAdapter;
  connection: $ZigGeneratedClasses.MySQLConnection | null = null;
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

  #onConnected(err, connection) {
    if (!err && this.state === PooledConnectionState.closed) {
      return;
    }
    if (err) {
      err = wrapError(err);
    } else {
      this.connection = connection;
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
    return err instanceof MySQLError && (err as any).code === "ERR_MYSQL_CONNECTION_FAILED";
  }

  #canKeepRetrying(): boolean {
    const adapter = this.adapter;
    if (adapter.closed || (adapter.waitingQueue.length === 0 && adapter.reservedQueue.length === 0)) {
      return false;
    }
    const connectionTimeout = $getByIdDirect(adapter.connectionInfo, "connectionTimeout") ?? 30 * 1000;
    return connectionTimeout > 0 && performance.now() - this.connectStartedAt < connectionTimeout;
  }

  static #retryTimerFired(self: PooledMySQLConnection, err: Error | null) {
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
      err = wrapError(err);
      Error.captureStackTrace(err, this.#onClose);
    }
    if (this.state === PooledConnectionState.pending && this.#isConnectFailure(err) && this.#canKeepRetrying()) {
      this.connection = null;
      const delay = Math.min(20 * 2 ** ++this.connectAttempts, 1000);
      this.retryTimer = setTimeout(PooledMySQLConnection.#retryTimerFired, delay, this, err);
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
    this.adapter.readyConnections.delete(this);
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

  constructor(connectionInfo: Bun.SQL.__internal.DefinedPostgresOrMySQLOptions, adapter: MySQLAdapter) {
    this.state = PooledConnectionState.pending;
    this.adapter = adapter;
    this.connectionInfo = connectionInfo;
    this.#startConnection();
  }

  async #startConnection() {
    this.connection = await PooledMySQLConnection.createConnection(
      this.connectionInfo,
      this.#onConnected.bind(this),
      this.#onClose.bind(this),
      () => this.state === PooledConnectionState.closed || this.adapter.closed,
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
        case "ERR_MYSQL_PASSWORD_REQUIRED":
        case "ERR_MYSQL_MISSING_AUTH_DATA":
        case "ERR_MYSQL_FAILED_TO_ENCRYPT_PASSWORD":
        case "ERR_MYSQL_INVALID_PUBLIC_KEY":
        case "ERR_MYSQL_UNSUPPORTED_PROTOCOL_VERSION":
        case "ERR_MYSQL_UNSUPPORTED_AUTH_PLUGIN":
        case "ERR_MYSQL_AUTHENTICATION_FAILED":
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

class MySQLAdapter
  extends SQLDialect
  implements
    DatabaseAdapter<PooledMySQLConnection, $ZigGeneratedClasses.MySQLConnection, $ZigGeneratedClasses.MySQLQuery>
{
  public readonly connectionInfo: Bun.SQL.__internal.DefinedPostgresOrMySQLOptions;
  public readonly supportsReservedConnections = true;
  readonly quote = "`";
  readonly begin = "START TRANSACTION";

  public readonly connections: PooledMySQLConnection[];
  public readonly readyConnections: Set<PooledMySQLConnection> = new Set();

  public waitingQueue: Array<(err: Error | null, result: any) => void> = [];
  public reservedQueue: Array<(err: Error | null, result: any) => void> = [];

  public poolStarted: boolean = false;
  public closed: boolean = false;
  public totalQueries: number = 0;
  public onAllQueriesFinished: (() => void) | null = null;
  #most = 0;
  #refusedAt = -Infinity;
  #tries = 0;
  public readonly callbackAsyncContext: any;

  constructor(connectionInfo: Bun.SQL.__internal.DefinedPostgresOrMySQLOptions) {
    super();
    this.connectionInfo = connectionInfo;
    this.connections = new Array(connectionInfo.max);
    this.callbackAsyncContext =
      connectionInfo?.onconnect || connectionInfo?.onclose ? $getInternalField($asyncContext, 0) : undefined;
  }

  error(code: string, message: string): Error {
    return new MySQLError(message, { code: `ERR_MYSQL_${code}` });
  }

  escapeIdentifier(str: string) {
    return "`" + str.replaceAll("`", "``") + "`";
  }

  cancelConnect(onConnected: OnConnected<PooledMySQLConnection>): boolean {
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

  getConnectionForQuery(pooledConnection: PooledMySQLConnection) {
    if (!pooledConnection.connection) {
      throw this.connectionClosedError();
    }
    return pooledConnection.connection;
  }

  attachConnectionCloseHandler(connection: PooledMySQLConnection, handler: (err: Error) => void): void {
    if (connection.onClose) {
      connection.onClose(handler as () => void);
    }
  }

  detachConnectionCloseHandler(connection: PooledMySQLConnection, handler: (err: Error) => void): void {
    if (connection.queries) {
      connection.queries.delete(handler as () => void);
    }
  }

  getFinishDistributedSQL(commit: boolean, name: string): string {
    return commit ? this.getCommitDistributedSQL(name) : this.getRollbackDistributedSQL(name);
  }
  array(_values: any[], _typeNameOrID?: number | ArrayType): SQLArrayParameter {
    throw new Error("MySQL doesn't support arrays");
  }
  getTransactionCommands(options?: string): import("./shared").TransactionCommands {
    let BEGIN = "START TRANSACTION";
    if (options) {
      const validation = this.validateTransactionOptions(options);
      if (!validation.valid) {
        throw new Error(validation.error);
      }
      BEGIN = `START TRANSACTION ${options}`;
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
      BEGIN: `XA START '${name}'`,
      COMMIT: `XA PREPARE '${name}'`,
      ROLLBACK: `XA ROLLBACK '${name}'`,
      SAVEPOINT: "SAVEPOINT",
      RELEASE_SAVEPOINT: "RELEASE SAVEPOINT",
      ROLLBACK_TO_SAVEPOINT: "ROLLBACK TO SAVEPOINT",
      BEFORE_COMMIT_OR_ROLLBACK: `XA END '${name}'`,
    } as unknown as import("./shared").TransactionCommands;
  }

  validateTransactionOptions(options: string): { valid: boolean; error?: string } {
    // The string is interpolated into `START TRANSACTION ${options}`, so refuse anything
    // that could terminate the statement or start a new one.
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
    return `XA COMMIT '${name}'`;
  }

  getRollbackDistributedSQL(name: string): string {
    const validation = this.validateDistributedTransactionName(name);
    if (!validation.valid) {
      throw new Error(validation.error);
    }
    return `XA ROLLBACK '${name}'`;
  }

  createQueryHandle(sql: string, values: unknown[], flags: number) {
    if (!(flags & SQLQueryFlags.allowUnsafeTransaction)) {
      if (this.connectionInfo.max !== 1) {
        if (isUnsafeTransactionStart(sql)) {
          throw new MySQLError("Only use sql.begin, sql.reserved or max: 1", {
            code: "ERR_MYSQL_UNSAFE_TRANSACTION",
          });
        }
      }
    }

    return createMySQLQuery(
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
      const nonReservedConnections = Array.from(this.readyConnections).filter(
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

  release(connection: PooledMySQLConnection, connectingEvent: boolean = false, established: boolean = false) {
    if (!connectingEvent) {
      if (connection.queryCount > 0) {
        connection.queryCount--;
        this.totalQueries = Math.max(0, this.totalQueries - 1);
      }
    }
    const currentQueryCount = connection.queryCount;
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

    if (connection.flags & PooledConnectionFlags.reserved) {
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
    const preReserved: PooledMySQLConnection[] = [];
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
    if (this.readyConnections.size > 0) return true;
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
    if (this.readyConnections.size > 0) {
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

    this.readyConnections.clear();
    this.waitingQueue.length = 0;
    return Promise.all(promises);
  }

  async close(options?: { timeout?: number }) {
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

    if (this.readyConnections.size === 0) {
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
          // (an unassigned hole is a connection still being created, so it
          // lands in the "pending" branch below)
          if (connection?.state === PooledConnectionState.closed) {
            if (connection.retry()) {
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
      const firstConnection = new PooledMySQLConnection(this.connectionInfo, this);
      this.connections[0] = firstConnection;
      if (reserved) {
        firstConnection.flags |= PooledConnectionFlags.preReserved; // lets pre reserve the first connection
      }
      for (let i = 1; i < pollSize; i++) {
        this.connections[i] = new PooledMySQLConnection(this.connectionInfo, this);
      }
      return;
    }
    if (reserved) {
      let connectionWithLeastQueries: PooledMySQLConnection | null = null;
      let leastQueries = Infinity;
      for (const connection of this.readyConnections) {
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
        this.readyConnections.delete(connection);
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

export default {
  MySQLAdapter,
};
