#include "./root_certs.h"
#include "./root_certs_header.h"
#include "./internal/internal.h"
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include "./default_ciphers.h"

// System-specific includes for certificate loading
#include "./root_certs_platform.h"
#ifdef _WIN32
#include <windows.h>
#include <wincrypt.h>
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#else
// Linux/Unix includes
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
static const int root_certs_size = sizeof(root_certs) / sizeof(root_certs[0]);

extern "C" void BUN__warn__extra_ca_load_failed(const char* filename, const char* error_msg);

// Forward declarations for platform-specific functions
// (Actual implementations are in platform-specific files)

struct us_default_ca_sources {
  bool bundled;
  bool system;
};
extern "C" us_default_ca_sources Bun__defaultCASources();

// Platform-specific system certificate loading implementations are separated:
// - macOS: root_certs_darwin.cpp (Security framework with dynamic loading)
// - Windows: root_certs_windows.cpp (Windows CryptoAPI)
// - Linux/Unix: us_load_system_certificates_linux() below

// This callback is used to avoid the default passphrase callback in OpenSSL
// which will typically prompt for the passphrase. The prompting is designed
// for the OpenSSL CLI, but works poorly for this case because it involves
// synchronous interaction with the controlling terminal, something we never
// want, and use this function to avoid it.
int us_no_password_callback(char *buf, int size, int rwflag, void *u) {
  return 0;
}

static X509 *
us_ssl_ctx_get_X509_without_callback_from(struct us_cert_string_t content) {
  X509 *x = NULL;
  BIO *in;

  ERR_clear_error(); // clear error stack for SSL_CTX_use_certificate()

  in = BIO_new_mem_buf(content.str, content.len);
  if (in == NULL) {
    OPENSSL_PUT_ERROR(SSL, ERR_R_BUF_LIB);
  } else {
    x = PEM_read_bio_X509(in, NULL, us_no_password_callback, NULL);
    if (x == NULL) {
      OPENSSL_PUT_ERROR(SSL, ERR_R_PEM_LIB);
    }

    // NOTE: PEM_read_bio_X509 allocates, so input BIO must be freed.
    BIO_free(in);
  }
  return x;
}

static STACK_OF(X509) *us_ssl_ctx_load_all_certs_from_file(const char *filename) {
  BIO *in = NULL;
  STACK_OF(X509) *certs = NULL;
  X509 *x = NULL;
  unsigned long last_err;
  int saved_errno = 0;

  ERR_clear_error(); // clear error stack for SSL_CTX_use_certificate()

  in = BIO_new_file(filename, "r");
  if (in == NULL) {
    saved_errno = errno;
    OPENSSL_PUT_ERROR(SSL, ERR_R_SYS_LIB);
    goto end;
  }

  certs = sk_X509_new_null();
  if (certs == NULL) {
    OPENSSL_PUT_ERROR(SSL, ERR_R_MALLOC_FAILURE);
    goto end;
  }

  while ((x = PEM_read_bio_X509(in, NULL, us_no_password_callback, NULL))) {
    if (!sk_X509_push(certs, x)) {
      OPENSSL_PUT_ERROR(SSL, ERR_R_MALLOC_FAILURE);
      X509_free(x);
      goto end;
    }
  }

  last_err = ERR_peek_last_error();
  // Ignore error if its EOF/no start line found.
  if (ERR_GET_LIB(last_err) == ERR_LIB_PEM && ERR_GET_REASON(last_err) == PEM_R_NO_START_LINE) {
    ERR_clear_error();
  } else {
    goto end;
  }

  if (sk_X509_num(certs) == 0) {
    OPENSSL_PUT_ERROR(SSL, ERR_R_PEM_LIB);
    goto end;
  }

  BIO_free(in);
  return certs;

end:
  BIO_free(in);
  if (certs) {
    sk_X509_pop_free(certs, X509_free);
  }

  char error_msg[256];
  if (saved_errno != 0) {
    BUN__warn__extra_ca_load_failed(filename, strerror(saved_errno));
  } else {
    ERR_error_string_n(ERR_peek_last_error(), error_msg, sizeof(error_msg));
    BUN__warn__extra_ca_load_failed(filename, error_msg);
  }
  ERR_clear_error();

  return NULL;
}

static void us_internal_init_root_certs(
    X509 *root_cert_instances[root_certs_size],
    STACK_OF(X509) *&root_extra_cert_instances) {
  // This used to use an atomic_flag spinlock together with an atomic_bool.
  // The bool was set to true via atomic_exchange BEFORE the certificates were
  // actually parsed, so concurrent callers (e.g. Workers calling
  // tls.getCACertificates() or opening a TLS connection) observed
  // "initialized" and returned early while the STACK_OF(X509) pointers were
  // still being pushed to and realloc'd by this thread. That's a data race
  // which at best yields truncated/stale certificate lists and at worst
  // crashes inside BoringSSL (e.g. when a torn read hands a freed/garbage
  // pointer to PEM encode, or heap corruption from the concurrent access
  // lands in the middle of X509 parsing).
  //
  // std::call_once does exactly what we want: initialization runs exactly
  // once and every other caller blocks until it has fully completed.
  static std::once_flag root_cert_instances_once;
  std::call_once(root_cert_instances_once, [&]() {
    for (size_t i = 0; i < root_certs_size; i++) {
      root_cert_instances[i] =
          us_ssl_ctx_get_X509_without_callback_from(root_certs[i]);
    }

    // get extra cert option from environment variable
    const char *extra_certs = getenv("NODE_EXTRA_CA_CERTS");
    if (extra_certs && extra_certs[0]) {
      root_extra_cert_instances = us_ssl_ctx_load_all_certs_from_file(extra_certs);
    }
  });
}

extern "C" int us_internal_raw_root_certs(struct us_cert_string_t **out) {
  *out = root_certs;
  return root_certs_size;
}

struct us_default_ca_certificates {
  X509 *root_cert_instances[root_certs_size];
  STACK_OF(X509) *root_extra_cert_instances;
};

us_default_ca_certificates* us_get_default_ca_certificates() {
  static us_default_ca_certificates default_ca_certificates = {{NULL}, NULL};

  us_internal_init_root_certs(default_ca_certificates.root_cert_instances,
                              default_ca_certificates.root_extra_cert_instances);

  return &default_ca_certificates;
}

STACK_OF(X509) *us_get_root_extra_cert_instances() {
  // No NODE_EXTRA_CA_CERTS: nothing to report, and no reason to parse the bundled roots yet (that happens with the
  // first TLS context); tls.getCACertificates('extra') is often asked at startup before any connection is made.
  const char *extra_certs = getenv("NODE_EXTRA_CA_CERTS");
  if (!extra_certs || !extra_certs[0]) return nullptr;
  return us_get_default_ca_certificates()->root_extra_cert_instances;
}

// Single source of truth for the OS trust store. Loaded on first demand,
// independent of --use-system-ca / NODE_USE_SYSTEM_CA, so that
// tls.getCACertificates('system') matches Node.js (which always reads the
// system store for 'system'). The flag still gates whether these are merged
// into the *default* store used for connections — see us_get_default_ca_store.
STACK_OF(X509) *us_get_root_system_cert_instances() {
  static STACK_OF(X509) *system_certs = nullptr;
  static std::once_flag once;
  std::call_once(once, []() {
#ifdef __APPLE__
    us_load_system_certificates_macos(&system_certs);
#elif defined(_WIN32)
    us_load_system_certificates_windows(&system_certs);
#else
    us_load_system_certificates_linux(&system_certs);
#endif
  });
  return system_certs;
}

// Reads $SSL_CERT_FILE (skipping if set to empty string), falling back to
// X509_get_default_cert_file() when unset. Non-regular files (pipes/FIFOs) are
// read once under a process-wide mutex and cached for both the default store
// and the system store.
extern "C" void read_openssl_default_cert_file(
    void (*on_file)(void *ctx, const unsigned char *data, size_t len, bool has_stat, uint64_t dev, uint64_t ino),
    void *ctx) {
  if (!on_file) {
    return;
  }

  const char *env_file = getenv(X509_get_default_cert_file_env());
  const char *path = nullptr;
  if (env_file != nullptr) {
    if (env_file[0] == '\0') {
      return;
    }
    path = env_file;
  } else {
    path = X509_get_default_cert_file();
  }

  if (!path || path[0] == '\0') {
    return;
  }

  static std::mutex streamed_mutex;
  static bool has_streamed = false;
  static std::vector<unsigned char> *streamed_bytes = nullptr;

  std::unique_lock<std::mutex> lock(streamed_mutex);
  if (has_streamed) {
    const unsigned char *data = streamed_bytes->data();
    size_t len = streamed_bytes->size();
    lock.unlock();
    on_file(ctx, data, len, false, 0, 0);
    return;
  }

#ifdef _WIN32
  int fd = _open(path, _O_RDONLY | _O_BINARY);
  if (fd < 0) {
    return;
  }
  struct _stat64 st;
  bool is_reg = (_fstat64(fd, &st) == 0 && (st.st_mode & _S_IFMT) == _S_IFREG);
  std::vector<unsigned char> buf;
  unsigned char tmp[8192];
  for (;;) {
    int n = _read(fd, tmp, sizeof(tmp));
    if (n > 0) {
      buf.insert(buf.end(), tmp, tmp + n);
    } else if (n == 0) {
      break;
    } else {
      _close(fd);
      return;
    }
  }
  _close(fd);
#else
  int fd;
  do {
    fd = open(path, O_RDONLY | O_CLOEXEC);
  } while (fd < 0 && errno == EINTR);
  if (fd < 0) {
    return;
  }

  struct stat st;
  bool is_reg = (fstat(fd, &st) == 0 && S_ISREG(st.st_mode));
  std::vector<unsigned char> buf;
  unsigned char tmp[8192];
  for (;;) {
    ssize_t n = read(fd, tmp, sizeof(tmp));
    if (n > 0) {
      buf.insert(buf.end(), tmp, tmp + n);
    } else if (n == 0) {
      break;
    } else if (errno == EINTR) {
      continue;
    } else {
      close(fd);
      return;
    }
  }
  close(fd);
#endif

  if (is_reg) {
    uint64_t dev = static_cast<uint64_t>(st.st_dev);
    uint64_t ino = static_cast<uint64_t>(st.st_ino);
    lock.unlock();
    on_file(ctx, buf.data(), buf.size(), true, dev, ino);
    return;
  }

  streamed_bytes = new std::vector<unsigned char>(std::move(buf));
  has_streamed = true;
  const unsigned char *data = streamed_bytes->data();
  size_t len = streamed_bytes->size();
  lock.unlock();
  on_file(ctx, data, len, false, 0, 0);
}

static void add_pem_bytes_to_store(void *ctx, const unsigned char *data, size_t len, bool /*has_stat*/, uint64_t /*dev*/, uint64_t /*ino*/) {
  X509_STORE *store = static_cast<X509_STORE *>(ctx);
  if (!store || !data || len == 0 || len > INT_MAX) {
    return;
  }

  BIO *bio = BIO_new_mem_buf(data, static_cast<int>(len));
  if (!bio) {
    return;
  }

  STACK_OF(X509_INFO) *inf = PEM_X509_INFO_read_bio(bio, nullptr, us_no_password_callback, nullptr);
  BIO_free(bio);
  if (inf) {
    for (size_t i = 0; i < sk_X509_INFO_num(inf); i++) {
      X509_INFO *itmp = sk_X509_INFO_value(inf, i);
      if (itmp->x509) {
        X509_STORE_add_cert(store, itmp->x509);
      }
      if (itmp->crl) {
        X509_STORE_add_crl(store, itmp->crl);
      }
    }
    sk_X509_INFO_pop_free(inf, X509_INFO_free);
  }
  ERR_clear_error();
}

static std::mutex g_default_ca_mutex;
static bool g_has_default_ca_override = false;
static X509_STORE *g_shared_default_ca_store = nullptr;
static uint8_t g_default_ca_digest[SHA256_DIGEST_LENGTH] = {0};

static X509_STORE *us_build_default_ca_store_unlocked() {
  if (g_has_default_ca_override && g_shared_default_ca_store) {
    X509_STORE *copy = X509_STORE_new();
    if (!copy) return NULL;
    STACK_OF(X509_OBJECT) *objs = X509_STORE_get0_objects(g_shared_default_ca_store);
    if (objs) {
      for (size_t i = 0; i < sk_X509_OBJECT_num(objs); i++) {
        X509_OBJECT *obj = sk_X509_OBJECT_value(objs, i);
        if (obj && X509_OBJECT_get_type(obj) == X509_LU_X509) {
          X509 *cert = X509_OBJECT_get0_X509(obj);
          if (cert) {
            X509_up_ref(cert);
            X509_STORE_add_cert(copy, cert);
          }
        }
      }
    }
    return copy;
  }

  X509_STORE *store = X509_STORE_new();
  if (store == NULL) {
    return NULL;
  }

  read_openssl_default_cert_file(add_pem_bytes_to_store, store);

  const char *cert_dir = getenv(X509_get_default_cert_dir_env());
  if (!cert_dir) {
    cert_dir = X509_get_default_cert_dir();
  }
  if (cert_dir && cert_dir[0]) {
    X509_LOOKUP *lookup = X509_STORE_add_lookup(store, X509_LOOKUP_hash_dir());
    if (lookup == NULL) {
      X509_STORE_free(store);
      return NULL;
    }
    X509_LOOKUP_add_dir(lookup, cert_dir, X509_FILETYPE_PEM);
    ERR_clear_error();
  }

  const us_default_ca_sources sources = Bun__defaultCASources();
  us_default_ca_certificates *default_ca_certificates = us_get_default_ca_certificates();
  X509** root_cert_instances = default_ca_certificates->root_cert_instances;
  STACK_OF(X509) *root_extra_cert_instances = default_ca_certificates->root_extra_cert_instances;

  if (sources.bundled) {
    // load all root_cert_instances on the default ca store
    for (size_t i = 0; i < root_certs_size; i++) {
      X509 *cert = root_cert_instances[i];
      if (cert == NULL)
        continue;
      X509_up_ref(cert);
      X509_STORE_add_cert(store, cert);
    }
  }

  if (root_extra_cert_instances) {
    for (int i = 0; i < sk_X509_num(root_extra_cert_instances); i++) {
      X509 *cert = sk_X509_value(root_extra_cert_instances, i);
      X509_up_ref(cert);
      X509_STORE_add_cert(store, cert);
    }
  }

  if (sources.system) {
    STACK_OF(X509) *root_system_cert_instances = us_get_root_system_cert_instances();
    if (root_system_cert_instances) {
      for (int i = 0; i < sk_X509_num(root_system_cert_instances); i++) {
        X509 *cert = sk_X509_value(root_system_cert_instances, i);
        X509_up_ref(cert);
        X509_STORE_add_cert(store, cert);
      }
    }
  }

  return store;
}

extern "C" X509_STORE *us_get_default_ca_store() {
  std::lock_guard<std::mutex> lock(g_default_ca_mutex);
  return us_build_default_ca_store_unlocked();
}

static void collect_trusted_cert(STACK_OF(X509) *out, X509 *cert) {
  if (!out || !cert) return;
  if (i2d_X509_AUX(cert, nullptr) == i2d_X509(cert, nullptr) ||
      X509_check_trust(cert, X509_TRUST_SSL_SERVER, 0) == X509_TRUST_TRUSTED) {
    X509_up_ref(cert);
    sk_X509_push(out, cert);
  }
}

static void collect_pem_bytes_trusted(void *ctx, const unsigned char *data, size_t len, bool /*has_stat*/, uint64_t /*dev*/, uint64_t /*ino*/) {
  STACK_OF(X509) *out = static_cast<STACK_OF(X509) *>(ctx);
  if (!out || !data || len == 0) return;
  BIO *bio = BIO_new_mem_buf(data, static_cast<int>(len));
  if (!bio) return;
  ERR_clear_error();
  std::vector<X509 *> file_certs;
  while (X509 *cert = PEM_read_bio_X509_AUX(bio, nullptr, nullptr, nullptr)) {
    file_certs.push_back(cert);
  }
  unsigned long err = ERR_peek_last_error();
  bool ok = (err == 0) || (ERR_GET_LIB(err) == ERR_LIB_PEM && ERR_GET_REASON(err) == PEM_R_NO_START_LINE);
  if (ok) {
    for (X509 *cert : file_certs) {
      collect_trusted_cert(out, cert);
    }
  }
  for (X509 *cert : file_certs) {
    X509_free(cert);
  }
  BIO_free(bio);
  ERR_clear_error();
}

STACK_OF(X509) *us_get_openssl_default_certs() {
  STACK_OF(X509) *out = sk_X509_new_null();
  if (!out) return nullptr;

  std::unordered_set<std::string> seen_der;
  const us_default_ca_sources sources = Bun__defaultCASources();
  us_default_ca_certificates *defs = us_get_default_ca_certificates();
  auto cert_der_key = [](X509 *c) -> std::string {
    unsigned char *der = nullptr;
    int der_len = i2d_X509(c, &der);
    if (der_len <= 0 || !der) return {};
    std::string key(reinterpret_cast<const char *>(der), static_cast<size_t>(der_len));
    OPENSSL_free(der);
    return key;
  };
  if (sources.bundled && defs) {
    for (size_t i = 0; i < root_certs_size; i++) {
      X509 *c = defs->root_cert_instances[i];
      if (!c) continue;
      std::string key = cert_der_key(c);
      if (!key.empty()) seen_der.insert(std::move(key));
    }
  }

  STACK_OF(X509) *file_raw = sk_X509_new_null();
  if (file_raw) {
    read_openssl_default_cert_file(collect_pem_bytes_trusted, file_raw);
    for (int i = 0; i < sk_X509_num(file_raw); i++) {
      X509 *c = sk_X509_value(file_raw, i);
      std::string key = cert_der_key(c);
      if (!key.empty() && seen_der.insert(std::move(key)).second) {
        X509_up_ref(c);
        sk_X509_push(out, c);
      }
    }
    sk_X509_pop_free(file_raw, X509_free);
  }

  // Build loaded store (file + bundled + extra + system) so $SSL_CERT_DIR only
  // adds subjects not already in loaded roots, and use X509_LOOKUP_hash_dir()
  // so only valid <hash>.0 / <old_hash>.0 files are returned.
  X509_STORE *loaded = X509_STORE_new();
  X509_STORE *hashed = X509_STORE_new();
  X509_STORE_CTX *in_loaded = X509_STORE_CTX_new();
  X509_STORE_CTX *in_hashed = X509_STORE_CTX_new();
  const char *cert_dir = getenv(X509_get_default_cert_dir_env());
  if (!cert_dir) cert_dir = X509_get_default_cert_dir();

  if (loaded && hashed && in_loaded && in_hashed && cert_dir && cert_dir[0]) {
    for (int i = 0; i < sk_X509_num(out); i++) {
      X509 *c = sk_X509_value(out, i);
      X509_up_ref(c);
      X509_STORE_add_cert(loaded, c);
    }
    if (sources.bundled && defs) {
      for (size_t i = 0; i < root_certs_size; i++) {
        X509 *c = defs->root_cert_instances[i];
        if (!c) continue;
        X509_up_ref(c);
        X509_STORE_add_cert(loaded, c);
      }
    }
    if (defs && defs->root_extra_cert_instances) {
      for (int i = 0; i < sk_X509_num(defs->root_extra_cert_instances); i++) {
        X509 *c = sk_X509_value(defs->root_extra_cert_instances, i);
        if (!c) continue;
        X509_up_ref(c);
        X509_STORE_add_cert(loaded, c);
      }
    }
    if (sources.system) {
      STACK_OF(X509) *sys = us_get_root_system_cert_instances();
      if (sys) {
        for (int i = 0; i < sk_X509_num(sys); i++) {
          X509 *c = sk_X509_value(sys, i);
          if (!c) continue;
          X509_up_ref(c);
          X509_STORE_add_cert(loaded, c);
        }
      }
    }

    X509_LOOKUP *lookup = X509_STORE_add_lookup(hashed, X509_LOOKUP_hash_dir());
    if (lookup &&
        X509_LOOKUP_add_dir(lookup, cert_dir, X509_FILETYPE_PEM) == 1 &&
        X509_STORE_CTX_init(in_loaded, loaded, nullptr, nullptr) == 1 &&
        X509_STORE_CTX_init(in_hashed, hashed, nullptr, nullptr) == 1) {
#ifndef _WIN32
      // Split cert_dir on ':' (OpenSSL multi-dir convention).
      const char *p = cert_dir;
      while (*p) {
        const char *colon = strchr(p, ':');
        std::string dir_path = colon ? std::string(p, colon - p) : std::string(p);
        p = colon ? colon + 1 : p + strlen(p);
        if (dir_path.empty()) continue;
        DIR *d = opendir(dir_path.c_str());
        if (!d) continue;
        struct dirent *ent;
        while ((ent = readdir(d)) != nullptr) {
          if (ent->d_name[0] == '.') continue;
          std::string full = dir_path + "/" + ent->d_name;
          struct stat st;
          if (stat(full.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) continue;
          BIO *bio = BIO_new_file(full.c_str(), "rb");
          if (!bio) continue;
          while (X509 *cert = PEM_read_bio_X509_AUX(bio, nullptr, nullptr, nullptr)) {
            const X509_NAME *subject = X509_get_subject_name(cert);
            STACK_OF(X509) *found = X509_STORE_CTX_get1_certs(in_loaded, const_cast<X509_NAME *>(subject));
            if (found) {
              sk_X509_pop_free(found, X509_free);
              X509_free(cert);
              continue;
            }
            found = X509_STORE_CTX_get1_certs(in_hashed, const_cast<X509_NAME *>(subject));
            if (found) {
              for (int i = 0; i < sk_X509_num(found); i++) {
                X509 *root = sk_X509_value(found, i);
                unsigned char *der = nullptr;
                int der_len = i2d_X509(root, &der);
                if (der_len > 0 && der) {
                  std::string key(reinterpret_cast<const char *>(der), static_cast<size_t>(der_len));
                  OPENSSL_free(der);
                  if (seen_der.insert(std::move(key)).second) {
                    collect_trusted_cert(out, root);
                  }
                }
              }
              sk_X509_pop_free(found, X509_free);
            }
            X509_free(cert);
          }
          BIO_free(bio);
        }
        closedir(d);
      }
#endif
    }
  }
  if (in_hashed) X509_STORE_CTX_free(in_hashed);
  if (in_loaded) X509_STORE_CTX_free(in_loaded);
  if (hashed) X509_STORE_free(hashed);
  if (loaded) X509_STORE_free(loaded);
  ERR_clear_error();
  return out;
}

// Process-wide immutable default store. Safe to share across SSL_CTXs that
// don't add per-config CAs (the user-`ca` path in build_raw still calls
// us_get_default_ca_store() to get a fresh, mutable copy). This makes the
// ~150-root build a once-per-process cost instead of once-per-SSL_CTX, which
// is what kept Bun.connect({tls:true}) under the node-tls-server.test.ts
// 100ms cold-path budget in debug+ASAN.
extern "C" X509_STORE *us_get_shared_default_ca_store() {
  std::lock_guard<std::mutex> lock(g_default_ca_mutex);
  if (!g_shared_default_ca_store) {
    g_shared_default_ca_store = us_build_default_ca_store_unlocked();
  }
  if (g_shared_default_ca_store) X509_STORE_up_ref(g_shared_default_ca_store);
  return g_shared_default_ca_store;
}

extern "C" void us_set_default_ca_certificates(const char *const *certs, const size_t *lens, size_t count, int has_override) {
  if (!has_override) {
    std::lock_guard<std::mutex> lock(g_default_ca_mutex);
    g_has_default_ca_override = false;
    if (g_shared_default_ca_store) {
      X509_STORE_free(g_shared_default_ca_store);
      g_shared_default_ca_store = nullptr;
    }
    memset(g_default_ca_digest, 0, sizeof(g_default_ca_digest));
    return;
  }

  X509_STORE *store = X509_STORE_new();
  if (!store) return;

  SHA256_CTX sha;
  SHA256_Init(&sha);
  const uint8_t tag = 1;
  SHA256_Update(&sha, &tag, 1);
  SHA256_Update(&sha, &count, sizeof(count));
  for (size_t i = 0; i < count; i++) {
    if (!certs[i] || lens[i] == 0) continue;
    SHA256_Update(&sha, &lens[i], sizeof(lens[i]));
    SHA256_Update(&sha, certs[i], lens[i]);
    add_pem_bytes_to_store(store, reinterpret_cast<const unsigned char*>(certs[i]), lens[i], false, 0, 0);
  }
  uint8_t digest[SHA256_DIGEST_LENGTH];
  SHA256_Final(digest, &sha);

  std::lock_guard<std::mutex> lock(g_default_ca_mutex);
  if (g_shared_default_ca_store) {
    X509_STORE_free(g_shared_default_ca_store);
  }
  g_shared_default_ca_store = store;
  g_has_default_ca_override = true;
  memcpy(g_default_ca_digest, digest, sizeof(g_default_ca_digest));
}

extern "C" const uint8_t *us_get_default_ca_store_digest() {
  return g_default_ca_digest;
}

extern "C" const char *us_get_default_ciphers() {
  return DEFAULT_CIPHER_LIST;
}

// Platform-specific implementations for loading system certificates

#if defined(_WIN32)
// Windows implementation is split to avoid header conflicts:
// - root_certs_windows.cpp loads raw certificate data (uses Windows headers)
// - This file converts raw data to X509* (uses OpenSSL headers)

#include <vector>

struct RawCertificate {
  std::vector<unsigned char> data;
};

// Defined in root_certs_windows.cpp - loads raw certificate data
extern void us_load_system_certificates_windows_raw(
    std::vector<RawCertificate>& raw_certs);

// Convert raw Windows certificates to OpenSSL X509 format
void us_load_system_certificates_windows(STACK_OF(X509) **system_certs) {
  *system_certs = sk_X509_new_null();
  if (*system_certs == NULL) {
    return;
  }
  
  // Load raw certificates from Windows stores
  std::vector<RawCertificate> raw_certs;
  us_load_system_certificates_windows_raw(raw_certs);
  
  // Convert each raw certificate to X509
  for (const auto& raw_cert : raw_certs) {
    const unsigned char* data = raw_cert.data.data();
    X509* x509_cert = d2i_X509(NULL, &data, raw_cert.data.size());
    if (x509_cert != NULL) {
      sk_X509_push(*system_certs, x509_cert);
    }
  }
}

#else
// Linux and other Unix-like systems - implementation is in root_certs_linux.cpp
extern "C" void us_load_system_certificates_linux(STACK_OF(X509) **system_certs);
#endif