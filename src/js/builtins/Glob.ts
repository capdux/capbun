interface Glob {
  $pull(opts);
  $resolveSync(opts);
}

export function scan(this: Glob, opts) {
  if (this === globalThis) $throwTypeError("Expected this to be instanceof Glob");
  const valuesPromise = this.$pull(opts);
  async function* iter() {
    const values = (await valuesPromise) || [];
    yield* values;
  }
  return iter();
}

export function scanSync(this: Glob, opts) {
  if (this === globalThis) $throwTypeError("Expected this to be instanceof Glob");
  const arr = this.$resolveSync(opts) || [];
  function* iter() {
    yield* arr;
  }
  return iter();
}
