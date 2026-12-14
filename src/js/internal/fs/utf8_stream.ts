const EventEmitter = require("node:events");
const fsModule = require("node:fs");
const pathModule = require("node:path");

function getIncompleteUtf8TailBytes(str: string): number {
  return 0;
}

export class Utf8Stream extends EventEmitter {
  fd: number | null = null;
  file: string | Buffer | URL | undefined;
  writing = false;
  destroyed = false;
  closed = false;
  ending = false;
  errored: Error | null = null;
  sync: boolean;
  minLength: number;
  maxLength: number;
  append: boolean;
  mode: number;
  fsync: boolean;
  mkdir: boolean;
  #fs: any;
  #buf = "";
  #writingBuf = "";
  #reopening = false;
  #reopenPending = false;
  #opening = false;
  #needDrain = false;
  #periodicTimer: any = null;
  #endCallbacks: Array<() => void> = [];
  #flushCallbacks: Array<(err?: Error | null) => void> = [];

  constructor(opts: any = {}) {
    super();
    if (typeof opts === "string" || Buffer.isBuffer(opts) || opts instanceof URL) {
      opts = { dest: opts };
    }
    this.file = opts.dest;
    this.sync = Boolean(opts.sync);
    this.minLength = opts.minLength ?? 0;
    this.maxLength = opts.maxLength ?? Infinity;
    this.append = opts.append !== undefined ? Boolean(opts.append) : true;
    this.mode = opts.mode ?? 0o666;
    this.fsync = Boolean(opts.fsync);
    this.mkdir = Boolean(opts.mkdir);

    const customFs = opts.fs || {};
    this.#fs = {
      open: customFs.open || fsModule.open,
      openSync: customFs.openSync || fsModule.openSync,
      write: customFs.write || fsModule.write,
      writeSync: customFs.writeSync || fsModule.writeSync,
      close: customFs.close || fsModule.close,
      closeSync: customFs.closeSync || fsModule.closeSync,
      fsync: customFs.fsync || fsModule.fsync,
      fsyncSync: customFs.fsyncSync || fsModule.fsyncSync,
      mkdir: customFs.mkdir || fsModule.mkdir,
      mkdirSync: customFs.mkdirSync || fsModule.mkdirSync,
    };

    if (opts.periodicFlush && opts.periodicFlush > 0) {
      this.#periodicTimer = setInterval(() => {
        if (!this.destroyed && !this.closed && this.#buf.length > 0 && !this.writing) {
          this.flush();
        }
      }, opts.periodicFlush);
      if (this.#periodicTimer.unref) this.#periodicTimer.unref();
    }

    if (typeof opts.fd === "number") {
      this.fd = opts.fd;
      process.nextTick(() => {
        if (!this.destroyed && !this.closed) {
          this.emit("ready");
        }
      });
    } else if (this.file !== undefined) {
      this.#openFile(false);
    }
  }

  #getFlags(): string {
    return this.append ? "a" : "w";
  }

  #openFile(isReopen: boolean) {
    this.#opening = true;
    const file = this.file;
    const flags = this.#getFlags();

    const finishOpen = (err: Error | null, fd?: number) => {
      this.#opening = false;
      if (err) {
        this.#reopening = false;
        this.destroy(err);
        return;
      }
      this.fd = fd!;
      const wasReopen = isReopen || this.#reopening;
      this.#reopening = false;
      if (this.destroyed || this.closed) {
        this.#closeFd();
        return;
      }
      this.emit("ready");
      if (this.destroyed || this.closed) return;

      if (this.#reopenPending) {
        this.#reopenPending = false;
        this.reopen();
        return;
      }

      if (this.#buf.length > 0 && (this.ending || this.#buf.length >= this.minLength)) {
        this.#startWrite();
      } else if (this.ending) {
        this.#finishEnd();
      } else if (wasReopen) {
        process.nextTick(() => {
          if (!this.writing && !this.destroyed && !this.closed && this.#buf.length === 0) {
            this.emit("drain");
          }
        });
      }
    };

    if (this.sync) {
      try {
        if (this.mkdir && typeof file === "string") {
          this.#fs.mkdirSync(pathModule.dirname(file), { recursive: true });
        }
        const fd = this.#fs.openSync(file, flags, this.mode);
        finishOpen(null, fd);
      } catch (err: any) {
        finishOpen(err);
      }
      return;
    }

    const doOpen = () => {
      this.#fs.open(file, flags, this.mode, (err: Error | null, fd: number) => {
        finishOpen(err, fd);
      });
    };

    if (this.mkdir && typeof file === "string") {
      this.#fs.mkdir(pathModule.dirname(file), { recursive: true }, (err: Error | null) => {
        if (err) {
          finishOpen(err);
          return;
        }
        doOpen();
      });
    } else {
      doOpen();
    }
  }

  write(data: string | Uint8Array): boolean {
    if (this.destroyed || this.closed || this.ending) {
      return false;
    }
    const str = typeof data === "string" ? data : Buffer.from(data).toString("utf8");
    if (str.length === 0) {
      return this.#buf.length < this.maxLength;
    }
    this.#buf += str;

    if (this.fd === null || this.writing || this.#opening || this.#reopening) {
      this.#needDrain = true;
      return this.#buf.length < this.maxLength;
    }

    if (this.#buf.length >= this.minLength) {
      this.#startWrite();
    } else {
      this.#needDrain = true;
    }
    return !this.writing && this.#buf.length < this.maxLength;
  }

  #startWrite() {
    if (this.writing || this.fd === null || this.destroyed || this.closed) return;
    if (this.#buf.length === 0) {
      if (this.#reopenPending) {
        this.#reopenPending = false;
        this.#doReopenCloseAndOpen();
      } else if (this.ending) {
        this.#finishEnd();
      }
      return;
    }

    const chunk = this.#buf;
    this.#buf = "";
    this.#writingBuf = chunk;
    this.writing = true;

    const onWriteDone = (err: Error | null, bytesWritten?: number) => {
      this.writing = false;
      this.#writingBuf = "";
      if (err) {
        this.destroy(err);
        return;
      }

      if (this.destroyed || this.closed) {
        return;
      }

      if (this.#reopenPending) {
        this.#reopenPending = false;
        this.#doReopenCloseAndOpen();
        return;
      }

      if (this.#buf.length > 0 && (this.ending || this.#buf.length >= this.minLength)) {
        this.#startWrite();
        return;
      }

      const flushCbs = this.#flushCallbacks.splice(0);
      for (const cb of flushCbs) cb(null);

      if (this.ending && this.#buf.length === 0) {
        this.#finishEnd();
        return;
      }

      if (this.#needDrain || this.#buf.length === 0) {
        this.#needDrain = false;
        this.emit("drain");
      }
    };

    if (this.sync) {
      try {
        const buf = Buffer.from(chunk, "utf8");
        let offset = 0;
        while (offset < buf.length) {
          const n = this.#fs.writeSync(this.fd, buf, offset, buf.length - offset, null);
          offset += n;
        }
        onWriteDone(null, offset);
      } catch (err: any) {
        onWriteDone(err);
      }
      return;
    }

    this.#fs.write(this.fd, chunk, null, "utf8", (err: Error | null, bytesWritten: number) => {
      onWriteDone(err, bytesWritten);
    });
  }

  flush(cb?: (err?: Error | null) => void) {
    if (this.destroyed || this.closed) {
      if (cb) cb(this.errored);
      return;
    }
    if (cb) this.#flushCallbacks.push(cb);
    if (!this.writing && this.fd !== null && !this.#opening && !this.#reopening) {
      if (this.#buf.length > 0) {
        this.#startWrite();
      } else {
        const cbs = this.#flushCallbacks.splice(0);
        for (const fn of cbs) fn(null);
      }
    }
  }

  flushSync() {
    if (this.destroyed || this.closed || this.fd === null) return;
    if (this.#buf.length > 0) {
      const buf = Buffer.from(this.#buf, "utf8");
      this.#buf = "";
      let offset = 0;
      while (offset < buf.length) {
        offset += this.#fs.writeSync(this.fd, buf, offset, buf.length - offset, null);
      }
    }
    if (this.fsync) {
      this.#fs.fsyncSync(this.fd);
    }
  }

  reopen(file?: string | Buffer | URL) {
    if (this.destroyed || this.closed || this.ending) return;
    if (file !== undefined) {
      this.file = file;
    }
    this.#reopening = true;
    if (this.writing || this.#opening) {
      this.#reopenPending = true;
      return;
    }
    this.#doReopenCloseAndOpen();
  }

  #doReopenCloseAndOpen() {
    const oldFd = this.fd;
    this.fd = null;
    if (oldFd !== null) {
      if (this.sync) {
        try {
          this.#fs.closeSync(oldFd);
        } catch {}
        this.#openFile(true);
      } else {
        this.#fs.close(oldFd, () => {
          if (!this.destroyed && !this.closed) {
            this.#openFile(true);
          }
        });
      }
    } else {
      this.#openFile(true);
    }
  }

  end(cb?: () => void) {
    if (typeof cb === "function") {
      if (this.closed) {
        process.nextTick(cb);
      } else {
        this.#endCallbacks.push(cb);
      }
    }
    if (this.ending || this.destroyed || this.closed) return;
    this.ending = true;
    if (this.writing || this.#opening || this.#reopening) return;
    if (this.#buf.length > 0 && this.fd !== null) {
      this.#startWrite();
    } else {
      this.#finishEnd();
    }
  }

  #finishEnd() {
    if (this.closed) return;
    const finishClose = () => {
      this.#closeFd(() => {
        this.emit("finish");
        this.closed = true;
        this.emit("close");
        const cbs = this.#endCallbacks.splice(0);
        for (const fn of cbs) fn();
      });
    };

    if (this.fsync && this.fd !== null) {
      if (this.sync) {
        try {
          this.#fs.fsyncSync(this.fd);
        } catch {}
        finishClose();
      } else {
        this.#fs.fsync(this.fd, () => finishClose());
      }
    } else {
      finishClose();
    }
  }

  #closeFd(cb?: () => void) {
    if (this.#periodicTimer) {
      clearInterval(this.#periodicTimer);
      this.#periodicTimer = null;
    }
    const fd = this.fd;
    this.fd = null;
    if (fd === null) {
      if (cb) cb();
      return;
    }
    if (this.sync) {
      try {
        this.#fs.closeSync(fd);
      } catch {}
      if (cb) cb();
    } else {
      this.#fs.close(fd, () => {
        if (cb) cb();
      });
    }
  }

  destroy(err?: Error) {
    if (this.destroyed) return;
    this.destroyed = true;
    if (err) this.errored = err;
    this.#buf = "";
    const flushCbs = this.#flushCallbacks.splice(0);
    for (const fn of flushCbs) fn(err || null);
    this.#closeFd(() => {
      this.closed = true;
      if (err) this.emit("error", err);
      this.emit("close");
      const endCbs = this.#endCallbacks.splice(0);
      for (const fn of endCbs) fn();
    });
  }
}
