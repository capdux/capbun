function urlToHttpOptions(url) {
  const options = {
    __proto__: null,
    ...url,
    protocol: url.protocol,
    hostname:
      typeof url.hostname === "string" && url.hostname.startsWith("[") ? url.hostname.slice(1, -1) : url.hostname,
    hash: url.hash,
    search: url.search,
    pathname: url.pathname,
    path: `${url.pathname || ""}${url.search || ""}`,
    href: url.href,
  };
  if (url.port !== "") {
    options.port = Number(url.port);
  }
  if (url.username || url.password) {
    options.auth = `${decodeURIComponent(url.username)}:${decodeURIComponent(url.password)}`;
  }
  return options;
}

function isURLInstance(value) {
  return (
    value !== null &&
    typeof value === "object" &&
    typeof value.href === "string" &&
    typeof value.protocol === "string" &&
    value.auth === undefined &&
    value.path === undefined
  );
}

function toPathIfFileURL(fileURLOrPath) {
  if (fileURLOrPath instanceof URL) return Bun.fileURLToPath(fileURLOrPath);
  return isURLInstance(fileURLOrPath) ? require("node:url").fileURLToPath(fileURLOrPath) : fileURLOrPath;
}

export default {
  isURLInstance,
  toPathIfFileURL,
  urlToHttpOptions,
};
