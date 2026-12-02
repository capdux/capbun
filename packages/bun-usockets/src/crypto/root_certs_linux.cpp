#ifndef _WIN32
#ifndef __APPLE__

#include <algorithm>
#include <array>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string>
#include <unordered_set>
#include <vector>
#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/sha.h>
#include <openssl/x509.h>
#include <openssl/x509_vfy.h>

extern "C" void read_openssl_default_cert_file(
    void (*on_file)(void *ctx, const unsigned char *data, size_t len, bool has_stat, uint64_t dev, uint64_t ino),
    void *ctx);

namespace {

struct DevIno {
  uint64_t dev;
  uint64_t ino;

  bool operator==(const DevIno &other) const {
    return dev == other.dev && ino == other.ino;
  }
};

struct DevInoHash {
  size_t operator()(const DevIno &v) const {
    uint64_t h = v.dev * 0x9e3779b97f4a7c15ULL ^ v.ino;
    return static_cast<size_t>(h ^ (h >> 32));
  }
};

struct Sha256Hash {
  size_t operator()(const std::array<uint8_t, 32> &digest) const {
    size_t h = 0;
    memcpy(&h, digest.data(), sizeof(h));
    return h;
  }
};

int no_password_callback(char * /*buf*/, int /*size*/, int /*rwflag*/, void * /*u*/) {
  return 0;
}

struct SystemCertLoader {
  STACK_OF(X509) *cert_stack;
  std::unordered_set<DevIno, DevInoHash> seen_inodes;
  std::unordered_set<std::array<uint8_t, 32>, Sha256Hash> seen_ders;
  std::vector<unsigned char> buf;

  bool first_visit(uint64_t dev, uint64_t ino) {
    return seen_inodes.insert({dev, ino}).second;
  }

  bool has_visited(uint64_t dev, uint64_t ino) const {
    return seen_inodes.find({dev, ino}) != seen_inodes.end();
  }

  void load_pem(const unsigned char *data, size_t len) {
    if (!data || len == 0 || len > INT_MAX) {
      return;
    }

    BIO *bio = BIO_new_mem_buf(data, static_cast<int>(len));
    if (!bio) {
      return;
    }

    unsigned char *der = nullptr;
    long der_len = 0;
    while (PEM_bytes_read_bio(&der, &der_len, nullptr, "CERTIFICATE", bio, no_password_callback, nullptr) == 1) {
      if (der_len < 0) {
        OPENSSL_free(der);
        break;
      }

      std::array<uint8_t, 32> digest;
      SHA256(der, static_cast<size_t>(der_len), digest.data());
      if (seen_ders.find(digest) != seen_ders.end()) {
        OPENSSL_free(der);
        continue;
      }

      const unsigned char *p = der;
      X509 *cert = d2i_X509(nullptr, &p, der_len);
      OPENSSL_free(der);
      if (!cert) {
        break;
      }

      if (!sk_X509_push(cert_stack, cert)) {
        X509_free(cert);
        break;
      }
      seen_ders.insert(digest);
    }

    ERR_clear_error();
    BIO_free(bio);
  }

  void load_fd(int fd) {
    struct stat st;
    if (fstat(fd, &st) == 0 &&
        !first_visit(static_cast<uint64_t>(st.st_dev), static_cast<uint64_t>(st.st_ino))) {
      return;
    }

    buf.clear();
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
        return;
      }
    }

    load_pem(buf.data(), buf.size());
  }
};

void on_default_cert_file(void *ctx, const unsigned char *data, size_t len, bool has_stat, uint64_t dev, uint64_t ino) {
  SystemCertLoader *loader = static_cast<SystemCertLoader *>(ctx);
  if (has_stat) {
    loader->first_visit(dev, ino);
  }
  loader->load_pem(data, len);
}

} // namespace

// Helper function to load certificates from a bundle file
static void load_certs_from_bundle(const char *bundle_path, SystemCertLoader &loader) {
  int fd;
  do {
    fd = open(bundle_path, O_RDONLY | O_CLOEXEC);
  } while (fd < 0 && errno == EINTR);
  if (fd < 0) {
    return;
  }

  loader.load_fd(fd);
  close(fd);
}

// Helper function to load every regular file (after following links) directly in dir_path, in name order.
static void load_certs_from_directory(const char *dir_path, SystemCertLoader &loader) {
  DIR *dir = opendir(dir_path);
  if (!dir) {
    return;
  }

  int dfd = dirfd(dir);
  struct stat dir_st;
  if (dfd >= 0 && fstat(dfd, &dir_st) == 0 &&
      !loader.first_visit(static_cast<uint64_t>(dir_st.st_dev), static_cast<uint64_t>(dir_st.st_ino))) {
    closedir(dir);
    return;
  }

  std::vector<std::string> names;
  struct dirent *entry;
  while ((entry = readdir(dir)) != nullptr) {
    if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
      continue;
    }
    names.emplace_back(entry->d_name);
  }

  std::sort(names.begin(), names.end(), [](const std::string &a, const std::string &b) {
    return std::lexicographical_compare(
        reinterpret_cast<const unsigned char *>(a.data()),
        reinterpret_cast<const unsigned char *>(a.data() + a.size()),
        reinterpret_cast<const unsigned char *>(b.data()),
        reinterpret_cast<const unsigned char *>(b.data() + b.size()));
  });

  for (const std::string &name : names) {
    struct stat st;
    if (dfd >= 0) {
      if (fstatat(dfd, name.c_str(), &st, 0) != 0) {
        continue;
      }
    } else {
      std::string full_path = std::string(dir_path) + "/" + name;
      if (stat(full_path.c_str(), &st) != 0) {
        continue;
      }
    }

    if (!S_ISREG(st.st_mode)) {
      continue;
    }
    if (loader.has_visited(static_cast<uint64_t>(st.st_dev), static_cast<uint64_t>(st.st_ino))) {
      continue;
    }

    int fd;
    if (dfd >= 0) {
      do {
        fd = openat(dfd, name.c_str(), O_RDONLY | O_CLOEXEC);
      } while (fd < 0 && errno == EINTR);
    } else {
      std::string full_path = std::string(dir_path) + "/" + name;
      do {
        fd = open(full_path.c_str(), O_RDONLY | O_CLOEXEC);
      } while (fd < 0 && errno == EINTR);
    }
    if (fd >= 0) {
      loader.load_fd(fd);
      close(fd);
    }
  }

  closedir(dir);
}

// Main function to load system certificates on Linux and other Unix-like systems
extern "C" void us_load_system_certificates_linux(STACK_OF(X509) **system_certs) {
  *system_certs = sk_X509_new_null();
  if (*system_certs == NULL) {
    return;
  }

  SystemCertLoader loader;
  loader.cert_stack = *system_certs;

  // The default store reads this file too, so read_openssl_default_cert_file reads it for both.
  const char *default_file = X509_get_default_cert_file();
  read_openssl_default_cert_file(on_default_cert_file, &loader);

#ifdef __ANDROID__
  static const char *WELL_KNOWN_BUNDLES[] = { nullptr };
  static const char *WELL_KNOWN_DIRS[] = {
    "/apex/com.android.conscrypt/cacerts",  // API 30+ (mainline updatable)
    "/system/etc/security/cacerts",         // base system store
    "/data/misc/user/0/cacerts-added",      // user-installed
    nullptr
  };
#else
  static const char *WELL_KNOWN_BUNDLES[] = {
    "/etc/ssl/certs/ca-certificates.crt",                  // Debian/Ubuntu/Gentoo/Arch/NixOS
    "/etc/pki/tls/certs/ca-bundle.crt",                    // Fedora/RHEL 6
    "/etc/ssl/ca-bundle.pem",                              // openSUSE
    "/etc/pki/tls/cert.pem",                               // Fedora/RHEL 7+
    "/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem",   // CentOS/RHEL 7+, Amazon Linux
    "/etc/ssl/cert.pem",                                   // Alpine, FreeBSD
    "/usr/local/etc/openssl/cert.pem",
    "/usr/local/share/ca-certificates/ca-certificates.crt",
    nullptr
  };

  static const char *WELL_KNOWN_DIRS[] = {
    "/etc/ssl/certs",
    "/etc/pki/tls/certs",
    "/usr/share/ca-certificates",
    "/usr/local/share/certs",
    "/etc/openssl/certs",
    "/var/ssl/certs",
    "/usr/local/etc/openssl/certs",
    "/System/Library/OpenSSL/certs",
    nullptr
  };
#endif

  const char *ssl_cert_file = getenv(X509_get_default_cert_file_env());
  if (ssl_cert_file == nullptr) {
    for (const char **path = WELL_KNOWN_BUNDLES; *path != nullptr; path++) {
      // default_file is in this list, and a FIFO there cannot be opened a second time.
      if (!default_file || strcmp(*path, default_file) != 0) {
        load_certs_from_bundle(*path, loader);
      }
    }
  }

  const char *ssl_cert_dir = getenv(X509_get_default_cert_dir_env());
  if (ssl_cert_dir != nullptr) {
    // OpenSSL accepts several directories separated by ':' here.
    const char *p = ssl_cert_dir;
    while (*p != '\0') {
      const char *colon = strchr(p, ':');
      size_t len = colon ? static_cast<size_t>(colon - p) : strlen(p);
      if (len > 0) {
        std::string dir(p, len);
        load_certs_from_directory(dir.c_str(), loader);
      }
      if (!colon) {
        break;
      }
      p = colon + 1;
    }
  } else {
#ifndef __ANDROID__
    const char *default_dir = X509_get_default_cert_dir();
    if (default_dir && default_dir[0] != '\0') {
      load_certs_from_directory(default_dir, loader);
    }
#endif
    for (const char **path = WELL_KNOWN_DIRS; *path != nullptr; path++) {
      load_certs_from_directory(*path, loader);
    }
  }
}

#endif // !__APPLE__
#endif // !_WIN32
