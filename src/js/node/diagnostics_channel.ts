// Hardcoded module "node:diagnostics_channel"
// Reference: https://github.com/nodejs/node/blob/fb47afc335ef78a8cef7eac52b8ee7f045300696/lib/diagnostics_channel.js

const { validateFunction } = require("internal/validators");

const SafeMap = Map;
const SafeFinalizationRegistry = FinalizationRegistry;

const ArrayPrototypeAt = Array.prototype.at;
const ArrayPrototypeIndexOf = Array.prototype.indexOf;
const ArrayPrototypePush = Array.prototype.push;
const ArrayPrototypeSlice = Array.prototype.slice;
const ArrayPrototypeSplice = Array.prototype.splice;
const ObjectGetPrototypeOf = Object.getPrototypeOf;
const ObjectSetPrototypeOf = Object.setPrototypeOf;
const SymbolHasInstance = Symbol.hasInstance;
const PromiseResolve = Promise.$resolve.bind(Promise);
const PromiseReject = Promise.$reject.bind(Promise);
const PromisePrototypeThen = (promise, onFulfilled, onRejected) => promise.then(onFulfilled, onRejected);

const kWeakRef = Symbol("kWeakRef");

// TODO: https://github.com/nodejs/node/blob/fb47afc335ef78a8cef7eac52b8ee7f045300696/src/node_util.h#L13
class WeakReference<T extends WeakKey> extends WeakRef<T> {
  #refs = 0;
  #strongRef: T | undefined = undefined;

  get() {
    return this.#strongRef ?? this.deref();
  }

  incRef() {
    if (++this.#refs === 1) {
      this.#strongRef = this.deref();
    }
    return this.#refs;
  }

  decRef() {
    if (--this.#refs === 0) {
      this.#strongRef = undefined;
    }
    return this.#refs;
  }
}

// Can't delete when weakref count reaches 0 as it could increment again.
// Only GC can be used as a valid time to clean up the channels map.
class WeakRefMap extends SafeMap {
  #finalizers = new SafeFinalizationRegistry(({ key, ref }) => {
    if (super.get(key) === ref) {
      this.delete(key);
    }
  });

  set(key, value) {
    const ref = new WeakReference(value);
    this.#finalizers.register(value, { key, ref });
    super.set(key, ref);
    return ref;
  }

  get(key) {
    return super.get(key)?.get();
  }

  incRef(key) {
    return super.get(key)?.incRef();
  }

  decRef(key) {
    return super.get(key)?.decRef();
  }
}

function markActive(channel) {
  ObjectSetPrototypeOf(channel, ActiveChannel.prototype);
  channel._subscribers = [];
  channel._stores = new SafeMap();
}

function maybeMarkInactive(channel) {
  // When there are no more active subscribers or bound, restore to fast prototype.
  if (!channel._subscribers.length && !channel._stores.size) {
    ObjectSetPrototypeOf(channel, Channel.prototype);
    channel._subscribers = undefined;
    channel._stores = undefined;
  }
}

const kNoScopes: any[] = [];

// Node throws without withScope(). dd-trace up to 5.35 binds an object of its own that lacks it.
function enterStore(store, context) {
  if (store.withScope) return store.withScope(context);
  const previous = store.getStore();
  store.enterWith(context);
  return { [Symbol.dispose]: () => store.enterWith(previous) };
}

function enterBoundStores(stores, data, scopes) {
  for (const entry of stores.entries()) {
    const store = entry[0];
    const transform = entry[1];
    let context = data;
    if (transform) {
      try {
        context = transform(data);
      } catch (err) {
        process.nextTick(() => reportError(err));
        continue;
      }
    }
    ArrayPrototypePush.$call(scopes, enterStore(store, context));
  }
}

/** Enters the stores and publishes. If that throws, no store stays entered. */
function enterStores(channel, data) {
  const stores = channel._stores;
  const scopes = stores?.size ? [] : kNoScopes;
  try {
    if (scopes !== kNoScopes) enterBoundStores(stores, data, scopes);
    channel.publish(data);
  } catch (err) {
    exitStores(scopes, true, err);
  }
  return scopes;
}

/** Throws `error` if `failed`, together with whatever the scopes throw. */
function exitStores(scopes, failed, error?) {
  for (let i = scopes.length - 1; i >= 0; i--) {
    try {
      scopes[i]?.[Symbol.dispose]();
    } catch (thrown) {
      error = failed ? new SuppressedError(thrown, error, "An error was suppressed during disposal.") : thrown;
      failed = true;
    }
  }

  if (failed) throw error;
}

class ActiveChannel {
  _subscribers;
  name;
  _stores;

  subscribe(subscription) {
    validateFunction(subscription, "subscription");

    this._subscribers = ArrayPrototypeSlice.$call(this._subscribers);
    ArrayPrototypePush.$call(this._subscribers, subscription);
    this[kWeakRef]?.incRef();
  }

  unsubscribe(subscription) {
    const index = ArrayPrototypeIndexOf.$call(this._subscribers, subscription);
    if (index === -1) return false;

    const subscribers = ArrayPrototypeSlice.$call(this._subscribers);
    ArrayPrototypeSplice.$call(subscribers, index, 1);
    this._subscribers = subscribers;

    this[kWeakRef]?.decRef();
    maybeMarkInactive(this);

    return true;
  }

  bindStore(store, transform) {
    const replacing = this._stores.has(store);
    if (!replacing) this[kWeakRef]?.incRef();
    this._stores.set(store, transform);
  }

  unbindStore(store) {
    if (!this._stores.has(store)) {
      return false;
    }

    this._stores.delete(store);

    this[kWeakRef]?.decRef();
    maybeMarkInactive(this);

    return true;
  }

  get hasSubscribers() {
    return true;
  }

  publish(data) {
    const subscribers = this._subscribers;
    for (let i = 0; i < (subscribers?.length || 0); i++) {
      try {
        const onMessage = subscribers[i];
        onMessage(data, this.name);
      } catch (err) {
        process.nextTick(() => reportError(err));
      }
    }
  }

  runStores(data, fn, thisArg, ...args) {
    const scopes = enterStores(this, data);
    let result;
    try {
      result = fn.$apply(thisArg, args);
    } catch (err) {
      exitStores(scopes, true, err);
    }
    exitStores(scopes, false);
    return result;
  }

  withStoreScope(data) {
    let scopes = enterStores(this, data);
    return {
      [Symbol.dispose]() {
        const current = scopes;
        scopes = kNoScopes;
        exitStores(current, false);
      },
    };
  }
}

class Channel {
  _subscribers;
  _stores;
  name;

  constructor(name) {
    this._subscribers = undefined;
    this._stores = undefined;
    this.name = name;

    this[kWeakRef] = channels.set(name, this);
  }

  static [SymbolHasInstance](instance) {
    if (instance == null) return false;
    const prototype = ObjectGetPrototypeOf(instance);
    return prototype === Channel.prototype || prototype === ActiveChannel.prototype;
  }

  subscribe(subscription) {
    markActive(this);
    this.subscribe(subscription);
  }

  unsubscribe() {
    return false;
  }

  bindStore(store, transform) {
    markActive(this);
    this.bindStore(store, transform);
  }

  unbindStore() {
    return false;
  }

  get hasSubscribers() {
    return false;
  }

  publish() {}

  runStores(data, fn, thisArg, ...args) {
    return fn.$apply(thisArg, args);
  }

  withStoreScope() {
    return {
      [Symbol.dispose]() {},
    };
  }
}

const channels = new WeakRefMap();

function channel(name) {
  const channel = channels.get(name);
  if (channel) return channel;

  if (typeof name !== "string" && typeof name !== "symbol") {
    throw $ERR_INVALID_ARG_TYPE("channel", ["string", "symbol"], name);
  }

  return new Channel(name);
}

function subscribe(name, subscription) {
  return channel(name).subscribe(subscription);
}

function unsubscribe(name, subscription) {
  return channel(name).unsubscribe(subscription);
}

function hasSubscribers(name) {
  const channel = channels.get(name);
  if (!channel) return false;

  return channel.hasSubscribers;
}

const traceEvents = ["start", "end", "asyncStart", "asyncEnd", "error"];

function assertChannel(value, name) {
  if (!(value instanceof Channel)) {
    throw $ERR_INVALID_ARG_TYPE(name, ["Channel"], value);
  }
}

class TracingChannel {
  start;
  end;
  asyncStart;
  asyncEnd;
  error;

  constructor(nameOrChannels) {
    if (typeof nameOrChannels === "string") {
      this.start = channel(`tracing:${nameOrChannels}:start`);
      this.end = channel(`tracing:${nameOrChannels}:end`);
      this.asyncStart = channel(`tracing:${nameOrChannels}:asyncStart`);
      this.asyncEnd = channel(`tracing:${nameOrChannels}:asyncEnd`);
      this.error = channel(`tracing:${nameOrChannels}:error`);
    } else if (typeof nameOrChannels === "object") {
      const { start, end, asyncStart, asyncEnd, error } = nameOrChannels;

      assertChannel(start, "nameOrChannels.start");
      assertChannel(end, "nameOrChannels.end");
      assertChannel(asyncStart, "nameOrChannels.asyncStart");
      assertChannel(asyncEnd, "nameOrChannels.asyncEnd");
      assertChannel(error, "nameOrChannels.error");

      this.start = start;
      this.end = end;
      this.asyncStart = asyncStart;
      this.asyncEnd = asyncEnd;
      this.error = error;
    } else {
      throw $ERR_INVALID_ARG_TYPE("nameOrChannels", ["string, object, or Channel"], nameOrChannels);
    }
  }

  subscribe(handlers) {
    for (const name of traceEvents) {
      if (!handlers[name]) continue;

      this[name]?.subscribe(handlers[name]);
    }
  }

  unsubscribe(handlers) {
    let done = true;

    for (const name of traceEvents) {
      if (!handlers[name]) continue;

      if (!this[name]?.unsubscribe(handlers[name])) {
        done = false;
      }
    }

    return done;
  }

  traceSync(fn, context = {}, thisArg, ...args) {
    const { start, end, error } = this;

    return start.runStores(context, () => {
      try {
        const result = fn.$apply(thisArg, args);
        context.result = result;
        return result;
      } catch (err) {
        context.error = err;
        error.publish(context);
        throw err;
      } finally {
        end.publish(context);
      }
    });
  }

  tracePromise(fn, context = {}, thisArg, ...args) {
    const { start, end, asyncStart, asyncEnd, error } = this;

    function reject(err) {
      context.error = err;
      error.publish(context);
      asyncStart.publish(context);
      // TODO: Is there a way to have asyncEnd _after_ the continuation?
      asyncEnd.publish(context);
      return PromiseReject(err);
    }

    function resolve(result) {
      context.result = result;
      asyncStart.publish(context);
      // TODO: Is there a way to have asyncEnd _after_ the continuation?
      asyncEnd.publish(context);
      return result;
    }

    return start.runStores(context, () => {
      try {
        let promise = fn.$apply(thisArg, args);
        // Convert thenables to native promises
        if (!(promise instanceof Promise)) {
          promise = PromiseResolve(promise);
        }
        return PromisePrototypeThen(promise, resolve, reject);
      } catch (err) {
        context.error = err;
        error.publish(context);
        throw err;
      } finally {
        end.publish(context);
      }
    });
  }

  traceCallback(fn, position = -1, context = {}, thisArg, ...args) {
    const { start, end, asyncStart, asyncEnd, error } = this;

    function wrappedCallback(err, res) {
      if (err) {
        context.error = err;
        error.publish(context);
      } else {
        context.result = res;
      }

      // Using runStores here enables manual context failure recovery
      asyncStart.runStores(context, () => {
        try {
          if (callback) {
            return callback.$apply(this, arguments);
          }
        } finally {
          asyncEnd.publish(context);
        }
      });
    }

    const callback = ArrayPrototypeAt.$call(args, position);
    validateFunction(callback, "callback");
    ArrayPrototypeSplice.$call(args, position, 1, wrappedCallback);

    return start.runStores(context, () => {
      try {
        return fn.$apply(thisArg, args);
      } catch (err) {
        context.error = err;
        error.publish(context);
        throw err;
      } finally {
        end.publish(context);
      }
    });
  }
}

function tracingChannel(nameOrChannels) {
  return new TracingChannel(nameOrChannels);
}

class BoundedChannel {
  start;
  end;

  constructor(nameOrChannels) {
    if (typeof nameOrChannels === "string") {
      this.start = channel(`bounded:${nameOrChannels}:start`);
      this.end = channel(`bounded:${nameOrChannels}:end`);
    } else if (typeof nameOrChannels === "object" && nameOrChannels !== null) {
      const { start, end } = nameOrChannels;

      assertChannel(start, "nameOrChannels.start");
      assertChannel(end, "nameOrChannels.end");

      this.start = start;
      this.end = end;
    } else {
      throw $ERR_INVALID_ARG_TYPE("nameOrChannels", ["string, object, or Channel"], nameOrChannels);
    }
  }

  subscribe(handlers) {
    if (handlers?.start) this.start.subscribe(handlers.start);
    if (handlers?.end) this.end.subscribe(handlers.end);
  }

  unsubscribe(handlers) {
    let done = true;
    if (handlers?.start && !this.start.unsubscribe(handlers.start)) {
      done = false;
    }
    if (handlers?.end && !this.end.unsubscribe(handlers.end)) {
      done = false;
    }
    return done;
  }

  get hasSubscribers() {
    return this.start.hasSubscribers || this.end.hasSubscribers;
  }

  withScope(context = {}) {
    if (!this.hasSubscribers) {
      return {
        [Symbol.dispose]() {},
      };
    }
    const { start, end } = this;
    let storeScope = start.withStoreScope(context);
    let disposed = false;
    return {
      [Symbol.dispose]() {
        if (disposed) return;
        disposed = true;
        const current = storeScope;
        storeScope = undefined;
        let failed = false;
        let error;
        try {
          end.publish(context);
        } catch (err) {
          failed = true;
          error = err;
        }
        exitStores(current ? [current] : kNoScopes, failed, error);
      },
    };
  }

  run(context = {}, fn, thisArg, ...args) {
    const scope = this.withScope(context);
    let result;
    try {
      result = fn.$apply(thisArg, args);
    } catch (err) {
      exitStores([scope], true, err);
    }
    scope[Symbol.dispose]();
    return result;
  }
}

function boundedChannel(nameOrChannels) {
  return new BoundedChannel(nameOrChannels);
}

export default {
  boundedChannel,
  channel,
  hasSubscribers,
  subscribe,
  tracingChannel,
  unsubscribe,
  BoundedChannel,
  Channel,
};
