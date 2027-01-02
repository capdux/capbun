/*
 * Authored by Alex Hultman, 2018-2019.
 * Intellectual property of third-party.

 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at

 *     http://www.apache.org/licenses/LICENSE-2.0

 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
// clang-format off
#if (defined(LIBUS_USE_OPENSSL) || defined(LIBUS_USE_WOLFSSL))

#include "internal/internal.h"
#include "libusockets.h"
#include <string.h>
#ifndef _WIN32
#include <errno.h>
#endif
#include <stdatomic.h>
#include <time.h>
#include <openssl/x509v3.h>

/* These are in sni_tree.cpp */
void *sni_new();
void sni_free(void *sni, void (*cb)(void *));
int sni_add(void *sni, const char *hostname, void *user);
void *sni_remove(void *sni, const char *hostname);
void *sni_find(void *sni, const char *hostname);

#ifdef LIBUS_USE_OPENSSL
#include <openssl/bio.h>
#include <openssl/dh.h>
#include <openssl/err.h>
#include <openssl/pool.h>
#include <openssl/ssl.h>
#elif LIBUS_USE_WOLFSSL
#include <wolfssl/openssl/bio.h>
#include <wolfssl/openssl/dh.h>
#include <wolfssl/openssl/err.h>
#include <wolfssl/openssl/ssl.h>
#include <wolfssl/options.h>
#endif

#include "./root_certs_header.h"
#include "./default_ciphers.h"

/* ──────────────────────────────────────────────────────────────────────────
 * Per-socket SSL model.
 *
 * SSL_CTX is owned externally (SecureContext / listener) and
 * never created here outside of us_ssl_ctx_from_options(). Each TLS socket carries a
 * heap-allocated us_ssl_socket_data_t at s->ssl, which owns one SSL* built
 * from a borrowed SSL_CTX. The loop dispatch path is:
 *
 *   loop.c readable → s->ssl ? us_internal_ssl_on_data : us_dispatch_data
 *
 * and us_internal_ssl_on_data decrypts then re-enters us_dispatch_data with
 * plaintext. Same shape for open/writable/close/end.
 * ────────────────────────────────────────────────────────────────────────── */

struct loop_ssl_data {
  char *ssl_read_input, *ssl_read_output;
  unsigned int ssl_read_input_length;
  unsigned int ssl_read_input_offset;

  struct us_socket_t *ssl_socket;
  BIO *shared_rbio;
  BIO *shared_wbio;
  BIO_METHOD *shared_biom;
  unsigned char suppress_write;
  unsigned char cork_handshake_write;
  struct us_socket_t **deferred_ends;
  size_t deferred_ends_len;
  size_t deferred_ends_cap;
};

enum {
  HANDSHAKE_PENDING = 0,
  HANDSHAKE_COMPLETED = 1,
  HANDSHAKE_RENEGOTIATION_PENDING = 2,
};

/* No per-socket SSL struct: `s->ssl` IS the BoringSSL `SSL*`, and the 6 state
 * bits live in `us_socket_t`'s pointer-alignment padding (see internal.h).
 * Per-connection reneg counters and SNI userdata, when needed at all, hang off
 * SSL ex_data so the common path (client connect, no reneg) does zero extra
 * allocation. */
#define s_ssl(s) ((SSL *)(s)->ssl)

/* SNI tree leaf — stored as the void* user in sni_tree.cpp. */
struct sni_node_t {
  SSL_CTX *ctx;
  void *user;
};

static _Atomic long ssl_ctx_live = 0;
static atomic_uint_fast64_t ssl_ctx_sid_counter = 1;

long us_ssl_ctx_live_count(void) {
  return atomic_load(&ssl_ctx_live);
}

/* ex_data indices, registered once at first SSL_CTX/SSL touch:
 *   - us_ctx_ex_idx (SSL_CTX): packed reneg {limit:u32,window:u32}; its
 *     free_func also decrements ssl_ctx_live so the counter tracks ACTUAL
 *     destruction (refcount→0), not every SSL_CTX_free.
 *   - us_sni_ex_idx (SSL_CTX): per-domain userdata (uWS HttpRouter*).
 *   - us_ssl_reneg_state_idx (SSL): per-connection reneg counter, malloc'd on
 *     first reneg attempt only — never on the hot path.
 *   - us_ssl_listener_ex_idx (SSL): the accepting us_listen_socket_t*. The
 *     SSL_CTX is shared and can outlive any one listener, so storing ls as the
 *     CTX-level servername_arg is a UAF after listener close (and overwritten
 *     on multi-listen).
 *
 * SSL_CTX creation runs from both the JS thread (SecureContext, Bun.connect/
 * listen) and the HTTP-client thread (HTTPContext.initWithOpts). A racy `<0`
 * check would let two threads each register the ctx_ex_idx free_func, double-
 * decrementing ssl_ctx_live forever after. (BoringSSL's CRYPTO_once is
 * internal-only, so use the platform primitive directly; root_certs.cpp does
 * the same via std::call_once.) */
static int us_ctx_ex_idx = -1;
static int us_sni_ex_idx = -1;
static int us_ctx_cache_ex_idx = -1;
static int us_ssl_reneg_state_idx = -1;
static int us_ssl_listener_ex_idx = -1;
static int us_ssl_sni_ex_idx = -1;
static int us_ssl_socket_ex_idx = -1;
static int us_ssl_session_sink_idx = -1;
static int us_ssl_spill_ex_idx = -1;
static int us_cred_x509_ex_idx = -1;
static int us_ssl_selected_cert_ex_idx = -1;
static int us_ssl_psk_ex_idx = -1;
static int us_ssl_sni_held_ex_idx = -1;

/* Ciphertext a client sent after its ClientHello (TLS 1.3 early data) while an asynchronous SNICallback has the
 * handshake suspended. The loop's read BIO is a window onto one recv(), so it can't wait there. */
struct us_ssl_held_t {
  unsigned int length;
  char data[];
};

/* A ChangeCipherSpec record, then as much rejected early data as BoringSSL skips (kMaxEarlyDataSkipped in tls_record.cc). */
#define US_SSL_SNI_HELD_MAX (6 + 16384)

struct us_ssl_psk_t {
  char identity[PSK_MAX_IDENTITY_LEN + 1];
  uint8_t key[PSK_MAX_PSK_LEN];
  unsigned int length;
};

static void us_ssl_psk_free(void *parent, void *ptr, CRYPTO_EX_DATA *ad,
                            int index, long argl, void *argp) {
  (void)parent; (void)ad; (void)index; (void)argl; (void)argp;
  if (!ptr) return;
  struct us_ssl_psk_t *psk = (struct us_ssl_psk_t *)ptr;
  OPENSSL_cleanse(psk->key, sizeof(psk->key));
  us_free(psk);
}

static void us_cred_x509_free(void *parent, void *ptr, CRYPTO_EX_DATA *ad,
                              int index, long argl, void *argp) {
  (void)parent; (void)ad; (void)index; (void)argl; (void)argp;
  if (ptr) X509_free((X509 *)ptr);
}

static void us_ssl_info_cb(const SSL *ssl, int type, int val) {
  (void)val;
  if (type != SSL_CB_HANDSHAKE_DONE) return;
  if (us_ssl_selected_cert_ex_idx < 0 || us_cred_x509_ex_idx < 0) return;
  const SSL_CREDENTIAL *cred = SSL_get0_selected_credential(ssl);
  if (!cred) return;
  X509 *leaf = (X509 *)SSL_CREDENTIAL_get_ex_data(cred, us_cred_x509_ex_idx);
  if (!leaf) return;
  X509 *prev = (X509 *)SSL_get_ex_data(ssl, us_ssl_selected_cert_ex_idx);
  if (prev == leaf) return;
  X509_up_ref(leaf);
  if (SSL_set_ex_data((SSL *)ssl, us_ssl_selected_cert_ex_idx, leaf) == 1) {
    if (prev) X509_free(prev);
  } else {
    X509_free(leaf);
  }
}
#ifdef _WIN32
static INIT_ONCE us_ex_idx_once = INIT_ONCE_STATIC_INIT;
#else
#include <pthread.h>
static pthread_once_t us_ex_idx_once = PTHREAD_ONCE_INIT;
#endif

#define US_RENEG_PACK(limit, window) ((void *)(uintptr_t)(((uint64_t)(limit) << 32) | (uint32_t)(window)))
#define US_RENEG_LIMIT(p)  ((uint32_t)((uint64_t)(uintptr_t)(p) >> 32))
#define US_RENEG_WINDOW(p) ((uint32_t)((uint64_t)(uintptr_t)(p)))

struct us_ssl_reneg_state_t {
  uint64_t window_start_ms;
  uint32_t count;
};

static void us_ctx_ex_free(void *parent, void *ptr, CRYPTO_EX_DATA *ad,
                           int index, long argl, void *argp) {
  (void)parent; (void)ptr; (void)ad; (void)index; (void)argl; (void)argp;
  atomic_fetch_sub(&ssl_ctx_live, 1);
}
static void us_ssl_reneg_state_free(void *parent, void *ptr, CRYPTO_EX_DATA *ad,
                                    int index, long argl, void *argp) {
  (void)parent; (void)ad; (void)index; (void)argl; (void)argp;
  us_free(ptr);
}

struct us_ssl_spill_t {
  char *buf;
  int len;
  int offset;
  int cap;
};

static void us_ssl_spill_free(void *parent, void *ptr, CRYPTO_EX_DATA *ad,
                              int index, long argl, void *argp) {
  (void)parent; (void)ad; (void)index; (void)argl; (void)argp;
  struct us_ssl_spill_t *sp = ptr;
  if (!sp) return;
  us_free(sp->buf);
  us_free(sp);
}

struct us_ssl_session_sink_t {
  void *owner;
  void (*on_new_session)(void *owner, SSL_SESSION *session);
  void (*on_free)(void *owner);
};
static void us_ssl_session_sink_free(void *parent, void *ptr, CRYPTO_EX_DATA *ad,
                                     int index, long argl, void *argp) {
  (void)parent; (void)ad; (void)index; (void)argl; (void)argp;
  if (!ptr) return;
  struct us_ssl_session_sink_t *sink = ptr;
  if (sink->on_free) sink->on_free(sink->owner);
  us_free(sink);
}
static int us_ssl_new_session_cb(SSL *ssl, SSL_SESSION *session) {
  if (us_ssl_session_sink_idx < 0) return 0;
  struct us_ssl_session_sink_t *sink = SSL_get_ex_data(ssl, us_ssl_session_sink_idx);
  if (sink && sink->on_new_session) {
    SSL_SESSION_up_ref(session);
    sink->on_new_session(sink->owner, session);
  }
  return 0;
}

/* Defined in Zig (`SSLContextCache.zig`): tombstones the cache entry on
 * SSL_CTX refcount→0 so the per-VM weak SSL_CTX cache learns the pointer is
 * dead without holding a ref of its own. */
extern void bun_ssl_ctx_cache_on_free(void *parent, void *ptr, CRYPTO_EX_DATA *ad,
                                      int index, long argl, void *argp);

struct us_sni_tree_t {
  void *tree;
  int refs;
  void (*on_server_name)(struct us_socket_t *, const char *hostname);
};

static void sni_node_destructor(void *user);
static void sni_ex_free(void *parent, void *ptr, CRYPTO_EX_DATA *ad,
                        int index, long argl, void *argp) {
  (void)parent; (void)ad; (void)index; (void)argl; (void)argp;
  struct us_sni_tree_t *sni = (struct us_sni_tree_t *)ptr;
  if (!sni) return;
  if (--sni->refs == 0) {
    sni_free(sni->tree, sni_node_destructor);
    us_free(sni);
  }
}

static void us_ex_idx_init(void) {
  us_ctx_ex_idx = SSL_CTX_get_ex_new_index(0, NULL, NULL, NULL, us_ctx_ex_free);
  us_sni_ex_idx = SSL_CTX_get_ex_new_index(0, NULL, NULL, NULL, NULL);
  us_ctx_cache_ex_idx = SSL_CTX_get_ex_new_index(0, NULL, NULL, NULL, bun_ssl_ctx_cache_on_free);
  us_ssl_reneg_state_idx = SSL_get_ex_new_index(0, NULL, NULL, NULL, us_ssl_reneg_state_free);
  us_ssl_listener_ex_idx = SSL_get_ex_new_index(0, NULL, NULL, NULL, NULL);
  us_ssl_sni_ex_idx = SSL_get_ex_new_index(0, NULL, NULL, NULL, sni_ex_free);
  us_ssl_socket_ex_idx = SSL_get_ex_new_index(0, NULL, NULL, NULL, NULL);
  us_ssl_session_sink_idx = SSL_get_ex_new_index(0, NULL, NULL, NULL, us_ssl_session_sink_free);
  us_ssl_spill_ex_idx = SSL_get_ex_new_index(0, NULL, NULL, NULL, us_ssl_spill_free);
  us_cred_x509_ex_idx = SSL_CREDENTIAL_get_ex_new_index(0, NULL, NULL, NULL, us_cred_x509_free);
  us_ssl_selected_cert_ex_idx = SSL_get_ex_new_index(0, NULL, NULL, NULL, us_cred_x509_free);
  us_ssl_psk_ex_idx = SSL_get_ex_new_index(0, NULL, NULL, NULL, us_ssl_psk_free);
  us_ssl_sni_held_ex_idx = SSL_get_ex_new_index(0, NULL, NULL, NULL, us_ssl_reneg_state_free);
}

#ifdef _WIN32
static BOOL CALLBACK us_ex_idx_init_win(PINIT_ONCE o, PVOID p, PVOID *c) {
  (void)o; (void)p; (void)c;
  us_ex_idx_init();
  return TRUE;
}
#endif

static inline void us_ex_idx_ensure(void) {
#ifdef _WIN32
  InitOnceExecuteOnce(&us_ex_idx_once, us_ex_idx_init_win, NULL, NULL);
#else
  pthread_once(&us_ex_idx_once, us_ex_idx_init);
#endif
}

static inline int us_ssl_ctx_ex_idx(void) {
  us_ex_idx_ensure();
  return us_ctx_ex_idx;
}

int us_ssl_ctx_cache_ex_idx(void) {
  us_ex_idx_ensure();
  return us_ctx_cache_ex_idx;
}

void us_ssl_set_session_sink(SSL *ssl, void *owner,
                             void (*on_new_session)(void *, SSL_SESSION *),
                             void (*on_free)(void *)) {
  us_ex_idx_ensure();
  struct us_ssl_session_sink_t *sink = us_malloc(sizeof(*sink));
  if (!sink) {
    if (on_free) on_free(owner);
    return;
  }
  sink->owner = owner;
  sink->on_new_session = on_new_session;
  sink->on_free = on_free;
  struct us_ssl_session_sink_t *old = SSL_get_ex_data(ssl, us_ssl_session_sink_idx);
  SSL_set_ex_data(ssl, us_ssl_session_sink_idx, sink);
  if (old) {
    if (old->on_free) old->on_free(old->owner);
    us_free(old);
  }
}

void *us_ssl_get_session_sink_owner(SSL *ssl) {
  if (us_ssl_session_sink_idx < 0) return NULL;
  struct us_ssl_session_sink_t *sink = SSL_get_ex_data(ssl, us_ssl_session_sink_idx);
  return sink ? sink->owner : NULL;
}

static inline void us_reneg_policy(SSL *ssl, uint32_t *limit, uint32_t *window) {
  void *packed = us_ctx_ex_idx >= 0
      ? SSL_CTX_get_ex_data(SSL_get_SSL_CTX(ssl), us_ctx_ex_idx) : NULL;
  *limit = packed ? US_RENEG_LIMIT(packed) : 3;
  *window = packed ? US_RENEG_WINDOW(packed) : 600;
}

static inline struct us_ssl_reneg_state_t *us_reneg_state(SSL *ssl) {
  us_ex_idx_ensure();
  struct us_ssl_reneg_state_t *st = SSL_get_ex_data(ssl, us_ssl_reneg_state_idx);
  if (!st) {
    st = us_calloc(1, sizeof(*st));
    SSL_set_ex_data(ssl, us_ssl_reneg_state_idx, st);
  }
  return st;
}

/* socket.c — raw TCP FIN that does NOT re-enter the SSL layer. */
extern void us_internal_socket_raw_shutdown(struct us_socket_t *s);

static void ssl_update_handshake(struct us_socket_t *s);

/* ── BIO plumbing ─────────────────────────────────────────────────────────
 * The same shared mem-BIO pair is reused for every SSL* on a loop. The write
 * BIO sends ciphertext straight to the wire via raw_write (which never
 * re-enters the SSL layer). */

int passphrase_cb(char *buf, int size, int rwflag, void *u) {
  const char *passphrase = (const char *)u;
  size_t passphrase_length = strlen(passphrase);
  if (passphrase_length > (size_t)size) return -1;
  memcpy(buf, passphrase, passphrase_length);
  return (int)passphrase_length;
}

static int BIO_s_custom_create(BIO *bio) {
  BIO_set_init(bio, 1);
  return 1;
}

static long BIO_s_custom_ctrl(BIO *bio, int cmd, long num, void *user) {
  switch (cmd) {
  case BIO_CTRL_FLUSH:
    return 1;
  default:
    return 0;
  }
}

static int ssl_spill_append(struct us_socket_t *s, const char *data, int length) {
  if (length <= 0) return 1;
  us_ex_idx_ensure();
  struct us_ssl_spill_t *sp = SSL_get_ex_data(s_ssl(s), us_ssl_spill_ex_idx);
  if (!sp) {
    sp = us_calloc(1, sizeof(*sp));
    if (!sp) return 0;
    SSL_set_ex_data(s_ssl(s), us_ssl_spill_ex_idx, sp);
  }
  if (sp->offset == sp->len) {
    sp->offset = 0;
    sp->len = 0;
  } else if (sp->offset > 0 && sp->len + length > sp->cap) {
    memmove(sp->buf, sp->buf + sp->offset, sp->len - sp->offset);
    sp->len -= sp->offset;
    sp->offset = 0;
  }
  int needed = sp->len + length;
  if (needed > sp->cap) {
    int new_cap = sp->cap ? sp->cap * 2 : 16384;
    if (new_cap < needed) new_cap = needed;
    char *new_buf = us_realloc(sp->buf, new_cap);
    if (!new_buf) return 0;
    sp->buf = new_buf;
    sp->cap = new_cap;
  }
  memcpy(sp->buf + sp->len, data, length);
  sp->len += length;
  s->ssl_has_spill = 1;
  s->flags.last_write_failed = 1;
  return 1;
}

/* Returns 1 when spill is empty, 0 if bytes remain (still backpressured),
 * or -1 on fatal peer disconnect write error (EPIPE / ECONNRESET). */
static int ssl_flush_spill_status(struct us_socket_t *s) {
  if (!s->ssl_has_spill || !s->ssl || !s_ssl(s)) return 1;
  struct us_ssl_spill_t *sp = SSL_get_ex_data(s_ssl(s), us_ssl_spill_ex_idx);
  if (!sp || sp->offset >= sp->len) {
    s->ssl_has_spill = 0;
    return 1;
  }
  while (sp->offset < sp->len) {
    int pending = sp->len - sp->offset;
#ifndef _WIN32
    errno = 0;
#endif
    int written = us_socket_raw_write(s, sp->buf + sp->offset, pending);
    if (written <= 0) {
#ifndef _WIN32
      if (errno == EPIPE || errno == ECONNRESET) return -1;
#endif
      return 0;
    }
    sp->offset += written;
    if (written < pending) return 0;
  }
  sp->offset = 0;
  sp->len = 0;
  s->ssl_has_spill = 0;
  return 1;
}

/* Returns 1 when spill is empty, 0 if bytes remain (still backpressured). */
static int ssl_flush_spill(struct us_socket_t *s) {
  return ssl_flush_spill_status(s) > 0;
}

static void ssl_discard_spill(struct us_socket_t *s) {
  if (s->ssl && s_ssl(s)) {
    struct us_ssl_spill_t *sp = SSL_get_ex_data(s_ssl(s), us_ssl_spill_ex_idx);
    if (sp) {
      sp->offset = 0;
      sp->len = 0;
    }
  }
  s->ssl_has_spill = 0;
}

static int BIO_s_custom_write(BIO *bio, const char *data, int length) {
  struct loop_ssl_data *loop_ssl_data = (struct loop_ssl_data *)BIO_get_data(bio);
  if (loop_ssl_data->suppress_write) {
    BIO_clear_retry_flags(bio);
    return length;
  }
  if (length <= 0) {
    BIO_clear_retry_flags(bio);
    return length;
  }

  struct us_socket_t *s = loop_ssl_data->ssl_socket;
  BIO_clear_retry_flags(bio);
  if (us_socket_is_closed(s) || s->ssl_close_pending) {
    return -1;
  }
  if (us_internal_poll_type(&s->p) == POLL_TYPE_SOCKET_SHUT_DOWN) {
    if (s->ssl_handshake_state == HANDSHAKE_PENDING && !SSL_is_server(s_ssl(s))) {
      return length;
    }
    return -1;
  }
  if (s->ssl_has_spill || loop_ssl_data->cork_handshake_write) {
    return ssl_spill_append(s, data, length) ? length : -1;
  }

  int written = us_socket_raw_write(s, data, length);
  if (written == length) return length;
  if (written > 0 || bsd_would_block()) {
    return ssl_spill_append(s, data + written, length - written) ? length : -1;
  }
  return -1;
}

static int BIO_s_custom_read(BIO *bio, char *dst, int length) {
  struct loop_ssl_data *loop_ssl_data = (struct loop_ssl_data *)BIO_get_data(bio);

  BIO_clear_retry_flags(bio);
  if (!loop_ssl_data->ssl_read_input_length) {
    BIO_set_retry_read(bio);
    return -1;
  }

  if ((unsigned int)length > loop_ssl_data->ssl_read_input_length) {
    length = loop_ssl_data->ssl_read_input_length;
  }

  memcpy(dst, loop_ssl_data->ssl_read_input + loop_ssl_data->ssl_read_input_offset, length);

  loop_ssl_data->ssl_read_input_offset += length;
  loop_ssl_data->ssl_read_input_length -= length;
  return length;
}

static struct loop_ssl_data *ssl_set_loop_data(struct us_socket_t *s) {
  struct us_loop_t *loop = s->group->loop;
  struct loop_ssl_data *loop_ssl_data = (struct loop_ssl_data *)loop->data.ssl_data;

  loop_ssl_data->ssl_read_input_length = 0;
  loop_ssl_data->ssl_read_input_offset = 0;
  loop_ssl_data->ssl_socket = s;
  loop_ssl_data->suppress_write = 0;
  loop_ssl_data->cork_handshake_write = 0;
  return loop_ssl_data;
}

void us_internal_init_loop_ssl_data(struct us_loop_t *loop) {
  if (!loop->data.ssl_data) {
    struct loop_ssl_data *loop_ssl_data = us_calloc(1, sizeof(struct loop_ssl_data));
    if (!loop_ssl_data) Bun__outOfMemory();
    loop_ssl_data->ssl_read_output =
        us_malloc(LIBUS_RECV_BUFFER_LENGTH + LIBUS_RECV_BUFFER_PADDING * 2);
    if (!loop_ssl_data->ssl_read_output) Bun__outOfMemory();

    OPENSSL_init_ssl(0, NULL);

    loop_ssl_data->shared_biom = BIO_meth_new(BIO_TYPE_MEM, "µS BIO");
    if (!loop_ssl_data->shared_biom) Bun__outOfMemory();
    BIO_meth_set_create(loop_ssl_data->shared_biom, BIO_s_custom_create);
    BIO_meth_set_write(loop_ssl_data->shared_biom, BIO_s_custom_write);
    BIO_meth_set_read(loop_ssl_data->shared_biom, BIO_s_custom_read);
    BIO_meth_set_ctrl(loop_ssl_data->shared_biom, BIO_s_custom_ctrl);

    loop_ssl_data->shared_rbio = BIO_new(loop_ssl_data->shared_biom);
    loop_ssl_data->shared_wbio = BIO_new(loop_ssl_data->shared_biom);
    if (!loop_ssl_data->shared_rbio || !loop_ssl_data->shared_wbio) Bun__outOfMemory();
    BIO_set_data(loop_ssl_data->shared_rbio, loop_ssl_data);
    BIO_set_data(loop_ssl_data->shared_wbio, loop_ssl_data);

    loop->data.ssl_data = loop_ssl_data;
  }
}

void us_internal_free_loop_ssl_data(struct us_loop_t *loop) {
  struct loop_ssl_data *loop_ssl_data = (struct loop_ssl_data *)loop->data.ssl_data;
  if (loop_ssl_data) {
    us_free(loop_ssl_data->deferred_ends);
    us_free(loop_ssl_data->ssl_read_output);
    BIO_free(loop_ssl_data->shared_rbio);
    BIO_free(loop_ssl_data->shared_wbio);
    BIO_meth_free(loop_ssl_data->shared_biom);
    us_free(loop_ssl_data);
    loop->data.ssl_data = 0;
  }
}

/* ── SSL_CTX construction ────────────────────────────────────────────────── */

static int us_ssl_ctx_use_privatekey_content(SSL_CTX *ctx, const char *content, int type) {
  int reason_code, ret = 0;
  BIO *in;
  EVP_PKEY *pkey = NULL;
  if (content == NULL) return 0;
  in = BIO_new_mem_buf(content, strlen(content));
  if (in == NULL) {
    OPENSSL_PUT_ERROR(SSL, ERR_R_BUF_LIB);
    goto end;
  }

  if (type == SSL_FILETYPE_PEM) {
    reason_code = ERR_R_PEM_LIB;
    pkey = PEM_read_bio_PrivateKey(in, NULL, SSL_CTX_get_default_passwd_cb(ctx),
                                   SSL_CTX_get_default_passwd_cb_userdata(ctx));
  } else if (type == SSL_FILETYPE_ASN1) {
    reason_code = ERR_R_ASN1_LIB;
    pkey = d2i_PrivateKey_bio(in, NULL);
  } else {
    OPENSSL_PUT_ERROR(SSL, SSL_R_BAD_SSL_FILETYPE);
    goto end;
  }

  if (pkey == NULL) {
    OPENSSL_PUT_ERROR(SSL, reason_code);
    goto end;
  }
  ret = SSL_CTX_use_PrivateKey(ctx, pkey);
  EVP_PKEY_free(pkey);
end:
  BIO_free(in);
  return ret;
}

static int add_ca_cert_to_ctx_store(SSL_CTX *ctx, const char *content, X509_STORE *store) {
  X509 *x = NULL;
  ERR_clear_error();
  int count = 0;
  if (content == NULL) return 0;
  BIO *in = BIO_new_mem_buf(content, strlen(content));
  if (in == NULL) {
    OPENSSL_PUT_ERROR(SSL, ERR_R_BUF_LIB);
    goto end;
  }

  while ((x = PEM_read_bio_X509(in, NULL, SSL_CTX_get_default_passwd_cb(ctx),
                                SSL_CTX_get_default_passwd_cb_userdata(ctx)))) {
    X509_STORE_add_cert(store, x);
    if (!SSL_CTX_add_client_CA(ctx, x)) {
      X509_free(x);
      BIO_free(in);
      return 0;
    }
    count++;
    X509_free(x);
  }
end:
  BIO_free(in);
  return count > 0;
}

static int add_crl_to_ctx_store(SSL_CTX *ctx, const char *content, X509_STORE *store) {
  X509_CRL *crl = NULL;
  ERR_clear_error();
  int count = 0;
  if (content == NULL) return 0;
  BIO *in = BIO_new_mem_buf(content, strlen(content));
  if (in == NULL) {
    OPENSSL_PUT_ERROR(SSL, ERR_R_BUF_LIB);
    goto end;
  }

  while ((crl = PEM_read_bio_X509_CRL(in, NULL, SSL_CTX_get_default_passwd_cb(ctx),
                                    SSL_CTX_get_default_passwd_cb_userdata(ctx)))) {
    if (!X509_STORE_add_crl(store, crl)) {
      X509_CRL_free(crl);
      BIO_free(in);
      return 0;
    }
    count++;
    X509_CRL_free(crl);
  }
end:
  BIO_free(in);
  return count > 0;
}

static int us_ssl_ctx_use_certificate_chain(SSL_CTX *ctx, const char *content) {
  BIO *in;
  int ret = 0;
  X509 *x = NULL;

  ERR_clear_error();
  if (content == NULL) return 0;
  in = BIO_new_mem_buf(content, strlen(content));
  if (in == NULL) {
    OPENSSL_PUT_ERROR(SSL, ERR_R_BUF_LIB);
    goto end;
  }

  x = PEM_read_bio_X509_AUX(in, NULL, SSL_CTX_get_default_passwd_cb(ctx),
                            SSL_CTX_get_default_passwd_cb_userdata(ctx));
  if (x == NULL) {
    OPENSSL_PUT_ERROR(SSL, ERR_R_PEM_LIB);
    goto end;
  }

  ret = SSL_CTX_use_certificate(ctx, x);
  if (ERR_peek_error() != 0) ret = 0;

  if (ret) {
    X509 *ca;
    int r;
    uint32_t err;

    SSL_CTX_clear_chain_certs(ctx);
    while ((ca = PEM_read_bio_X509(
                in, NULL, SSL_CTX_get_default_passwd_cb(ctx),
                SSL_CTX_get_default_passwd_cb_userdata(ctx))) != NULL) {
      r = SSL_CTX_add0_chain_cert(ctx, ca);
      if (!r) {
        X509_free(ca);
        ret = 0;
        goto end;
      }
    }
    err = ERR_peek_last_error();
    if (ERR_GET_LIB(err) == ERR_LIB_PEM &&
        ERR_GET_REASON(err) == PEM_R_NO_START_LINE) {
      ERR_clear_error();
    } else {
      ret = 0;
    }
  }
end:
  X509_free(x);
  BIO_free(in);
  return ret;
}

static int us_verify_callback(int preverify_ok, X509_STORE_CTX *ctx) {
  SSL *ssl = X509_STORE_CTX_get_ex_data(ctx, SSL_get_ex_data_X509_STORE_CTX_idx());
  if (ssl &&
      us_ssl_socket_ex_idx >= 0 && SSL_get_ex_data(ssl, us_ssl_socket_ex_idx) != NULL &&
      (SSL_get_verify_mode(ssl) & SSL_VERIFY_FAIL_IF_NO_PEER_CERT) != 0 &&
      !preverify_ok) {
    BIO *wbio = SSL_get_wbio(ssl);
    if (wbio) {
      struct loop_ssl_data *loop_ssl_data = (struct loop_ssl_data *)BIO_get_data(wbio);
      if (loop_ssl_data) loop_ssl_data->suppress_write = 1;
    }
    return 0;
  }
  /* Always continue; the user inspects via us_socket_verify_error after
   * on_handshake. See SSL_verify_cb docs — returning 1 lets us defer the
   * decision to JS without aborting mid-handshake. */
  return 1;
}

/* A blocked public key (blocked_spkis.cpp) is reported the way X509_verify_cert reports its own errors: to the SSL's
 * verify callback, which says whether to go on. Without one, as in quic.c and node:quic, this returns 0 as it would. */
static int us_x509_check_chain_extensions(X509_STORE_CTX *ctx, int purpose) {
  STACK_OF(X509) *chain = X509_STORE_CTX_get0_chain(ctx);
  if (!chain) return 1;
  X509_VERIFY_PARAM *param = X509_STORE_CTX_get0_param(ctx);
  unsigned long vflags = param ? X509_VERIFY_PARAM_get_flags(param) : 0;
  SSL *ssl = X509_STORE_CTX_get_ex_data(ctx, SSL_get_ex_data_X509_STORE_CTX_idx());
  int (*verify_callback)(int, X509_STORE_CTX *) = ssl ? SSL_get_verify_callback(ssl) : NULL;

  int num = (int)sk_X509_num(chain);
  int plen = 0;
  for (int i = 0; i < num; i++) {
    X509 *x = sk_X509_value(chain, (size_t)i);
    uint32_t ex_flags = X509_get_extension_flags(x);
    int err = X509_V_OK;

    if (!(vflags & X509_V_FLAG_IGNORE_CRITICAL) && (ex_flags & EXFLAG_CRITICAL)) {
      err = X509_V_ERR_UNHANDLED_CRITICAL_EXTENSION;
    } else {
      int must_be_ca = (i > 0);
      int purpose_ok = 1;
      if (purpose > 0) {
        if (must_be_ca && !(ex_flags & EXFLAG_BCONS) && (ex_flags & EXFLAG_KUSAGE) &&
            (X509_get_key_usage(x) & KU_KEY_CERT_SIGN)) {
          purpose_ok = !(ex_flags & EXFLAG_XKUSAGE) || (X509_check_purpose(x, purpose, 0) == 1);
        } else {
          purpose_ok = (X509_check_purpose(x, purpose, must_be_ca) == 1);
        }
      }
      if (!purpose_ok) {
        err = X509_V_ERR_INVALID_PURPOSE;
      } else if (must_be_ca && (ex_flags & EXFLAG_BCONS) && !X509_check_ca(x)) {
        err = X509_V_ERR_INVALID_CA;
      } else {
        long pathlen = X509_get_pathlen(x);
        if (i > 1 && (i == num - 1 || !(ex_flags & EXFLAG_SI)) && pathlen != -1 && plen > pathlen + 1) {
          err = X509_V_ERR_PATH_LENGTH_EXCEEDED;
        }
      }
    }

    if (err != X509_V_OK) {
      X509_STORE_CTX_set_error(ctx, err);
      if (!verify_callback || !verify_callback(0, ctx)) {
        return 0;
      }
      break;
    }

    if (!(ex_flags & EXFLAG_SI)) {
      plen++;
    }
  }
  return 1;
}

static int us_x509_verify_cert_partial(X509_STORE_CTX *ctx, STACK_OF(X509) *trusted_stack) {
  X509_VERIFY_PARAM *param = X509_STORE_CTX_get0_param(ctx);
  unsigned long vflags = param ? X509_VERIFY_PARAM_get_flags(param) : 0;
  X509 *leaf = X509_STORE_CTX_get0_cert(ctx);
  X509_STORE *store = X509_STORE_CTX_get0_store(ctx);
  STACK_OF(X509) *orig_untrusted = X509_STORE_CTX_get0_untrusted(ctx);

  if ((vflags & X509_V_FLAG_PARTIAL_CHAIN) && leaf && store) {
    X509_STORE_CTX *ctx_tmp = X509_STORE_CTX_new();
    if (ctx_tmp) {
      int ran_partial = 0;
      int ok = 0;
      if (X509_STORE_CTX_init(ctx_tmp, store, leaf, orig_untrusted)) {
        X509_VERIFY_PARAM *p_tmp = X509_STORE_CTX_get0_param(ctx_tmp);
        if (p_tmp && param) {
          X509_VERIFY_PARAM_set1(p_tmp, param);
          X509_VERIFY_PARAM_clear_flags(p_tmp, X509_V_FLAG_CRL_CHECK | X509_V_FLAG_CRL_CHECK_ALL);
        }
        if (trusted_stack) X509_STORE_CTX_set0_trusted_stack(ctx_tmp, trusted_stack);
        if (X509_verify_cert(ctx_tmp) == 1) {
          STACK_OF(X509) *chain = X509_STORE_CTX_get0_chain(ctx_tmp);
          int n = chain ? (int)sk_X509_num(chain) : 0;
          for (int i = 0; i < n; i++) {
            X509 *c = sk_X509_value(chain, (size_t)i);
            X509 *anchor = NULL;
            int anchor_owned = 0;
            if (trusted_stack) {
              for (size_t k = 0; k < sk_X509_num(trusted_stack); k++) {
                X509 *t = sk_X509_value(trusted_stack, k);
                if (X509_cmp(t, c) == 0) {
                  anchor = t;
                  break;
                }
              }
            } else {
              STACK_OF(X509) *matches = X509_STORE_CTX_get1_certs(ctx_tmp, X509_get_subject_name(c));
              if (matches) {
                for (size_t k = 0; k < sk_X509_num(matches); k++) {
                  X509 *t = sk_X509_value(matches, k);
                  if (X509_cmp(t, c) == 0) {
                    anchor = t;
                    X509_up_ref(anchor);
                    anchor_owned = 1;
                    break;
                  }
                }
                sk_X509_pop_free(matches, X509_free);
              }
            }
            if (anchor) {
              STACK_OF(X509) *partial_trusted = sk_X509_new_null();
              STACK_OF(X509) *partial_untrusted = sk_X509_new_null();
              if (partial_trusted && partial_untrusted && sk_X509_push(partial_trusted, anchor)) {
                for (int j = 1; j < i; j++) {
                  sk_X509_push(partial_untrusted, sk_X509_value(chain, (size_t)j));
                }
                X509_STORE_CTX_set0_trusted_stack(ctx, partial_trusted);
                X509_STORE_CTX_set_chain(ctx, partial_untrusted);
                ok = X509_verify_cert(ctx);
                X509_STORE_CTX_set0_trusted_stack(ctx, trusted_stack);
                X509_STORE_CTX_set_chain(ctx, orig_untrusted);
                ran_partial = 1;
              }
              sk_X509_free(partial_trusted);
              sk_X509_free(partial_untrusted);
              if (anchor_owned) X509_free(anchor);
              break;
            }
          }
        }
      }
      X509_STORE_CTX_free(ctx_tmp);
      if (ran_partial) return ok;
    }
  }
  return X509_verify_cert(ctx);
}

static int us_x509_verify_chain(X509_STORE_CTX *ctx, int purpose, STACK_OF(X509) *trusted_stack) {
  int ok = us_x509_verify_cert_partial(ctx, trusted_stack);
  if (ok == 1 && X509_STORE_CTX_get_error(ctx) == X509_V_OK) {
    ok = us_x509_check_chain_extensions(ctx, purpose);
  }
  int error = us_x509_store_ctx_blocked_key_error(ctx, purpose == X509_PURPOSE_SSL_SERVER);
  if (error == X509_V_OK) return ok;
  X509_STORE_CTX_set_error(ctx, error);
  SSL *ssl = X509_STORE_CTX_get_ex_data(ctx, SSL_get_ex_data_X509_STORE_CTX_idx());
  int (*verify_callback)(int, X509_STORE_CTX *) = ssl ? SSL_get_verify_callback(ssl) : NULL;
  return verify_callback ? verify_callback(0, ctx) : 0;
}

/* A self-issued leaf that may not sign certificates is its own anchor when the store holds that very certificate (#44365). */
int us_x509_verify_cert(X509_STORE_CTX *ctx, int purpose) {
  X509 *leaf = X509_STORE_CTX_get0_cert(ctx);
  if (leaf) {
    uint32_t flags = X509_get_extension_flags(leaf);
    if ((flags & EXFLAG_SI) && !(flags & EXFLAG_SS) && X509_check_purpose(leaf, purpose, 0) == 1) {
      STACK_OF(X509) *same_subject = X509_STORE_CTX_get1_certs(ctx, X509_get_subject_name(leaf));
      for (size_t i = 0; i < sk_X509_num(same_subject); i++) {
        if (X509_cmp(sk_X509_value(same_subject, i), leaf) == 0) {
          X509_VERIFY_PARAM_set_flags(X509_STORE_CTX_get0_param(ctx), X509_V_FLAG_PARTIAL_CHAIN);
          break;
        }
      }
      sk_X509_pop_free(same_subject, X509_free);
    }
  }

  X509_VERIFY_PARAM *param = X509_STORE_CTX_get0_param(ctx);
  unsigned long vflags = param ? X509_VERIFY_PARAM_get_flags(param) : 0;
  X509_STORE *store = X509_STORE_CTX_get0_store(ctx);
  if (store && !(vflags & (X509_V_FLAG_NO_CHECK_TIME | X509_V_FLAG_USE_CHECK_TIME))) {
    STACK_OF(X509) *valid_trusted = sk_X509_new_null();
    if (valid_trusted) {
      STACK_OF(X509_OBJECT) *objs = X509_STORE_get0_objects(store);
      if (objs) {
        for (size_t i = 0; i < sk_X509_OBJECT_num(objs); i++) {
          X509_OBJECT *obj = sk_X509_OBJECT_value(objs, i);
          if (X509_OBJECT_get_type(obj) == X509_LU_X509) {
            X509 *c = X509_OBJECT_get0_X509(obj);
            if (c &&
                X509_cmp_time(X509_get0_notBefore(c), NULL) <= 0 &&
                X509_cmp_time(X509_get0_notAfter(c), NULL) > 0) {
              sk_X509_push(valid_trusted, c);
            }
          }
        }
      }
      int use_valid_only = 0;
      X509_STORE_CTX *ctx1 = X509_STORE_CTX_new();
      if (ctx1) {
        if (X509_STORE_CTX_init(ctx1, store, leaf, X509_STORE_CTX_get0_untrusted(ctx))) {
          X509_VERIFY_PARAM *p1 = X509_STORE_CTX_get0_param(ctx1);
          if (p1 && param) X509_VERIFY_PARAM_set1(p1, param);
          SSL *ssl = X509_STORE_CTX_get_ex_data(ctx, SSL_get_ex_data_X509_STORE_CTX_idx());
          if (ssl) X509_STORE_CTX_set_ex_data(ctx1, SSL_get_ex_data_X509_STORE_CTX_idx(), ssl);
          X509_STORE_CTX_set0_trusted_stack(ctx1, valid_trusted);
          int ok1 = us_x509_verify_chain(ctx1, purpose, valid_trusted);
          int err1 = X509_STORE_CTX_get_error(ctx1);
          if (ok1 == 1 && err1 == X509_V_OK) {
            use_valid_only = 1;
          }
        }
        X509_STORE_CTX_free(ctx1);
      }
      if (use_valid_only) {
        X509_STORE_CTX_set0_trusted_stack(ctx, valid_trusted);
        int ok = us_x509_verify_chain(ctx, purpose, valid_trusted);
        X509_STORE_CTX_set0_trusted_stack(ctx, NULL);
        sk_X509_free(valid_trusted);
        return ok;
      }
      sk_X509_free(valid_trusted);
    }
  }
  int ok = us_x509_verify_chain(ctx, purpose, NULL);
  int verify_err = X509_STORE_CTX_get_error(ctx);
  STACK_OF(X509) *chain = X509_STORE_CTX_get0_chain(ctx);
  if (verify_err == X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT_LOCALLY &&
      !(vflags & X509_V_FLAG_PARTIAL_CHAIN) &&
      chain && sk_X509_num(chain) == 1) {
    X509 *single = sk_X509_value(chain, 0);
    if (single && X509_check_issued(single, single) != X509_V_OK) {
      verify_err = X509_V_ERR_UNABLE_TO_VERIFY_LEAF_SIGNATURE;
      X509_STORE_CTX_set_error(ctx, verify_err);
    }
  }
  if (chain && sk_X509_num(chain) >= 2 &&
      (verify_err == X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT ||
       verify_err == X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT_LOCALLY)) {
    for (int i = (int)sk_X509_num(chain) - 2; i >= 0; i--) {
      X509 *child = sk_X509_value(chain, (size_t)i);
      X509 *issuer = sk_X509_value(chain, (size_t)(i + 1));
      EVP_PKEY *pkey = issuer ? X509_get0_pubkey(issuer) : NULL;
      if (pkey && X509_verify(child, pkey) <= 0) {
        verify_err = X509_V_ERR_CERT_SIGNATURE_FAILURE;
        X509_STORE_CTX_set_error(ctx, verify_err);
        break;
      }
    }
  }
  if (!(vflags & (X509_V_FLAG_NO_CHECK_TIME | X509_V_FLAG_USE_CHECK_TIME)) &&
      chain &&
      (verify_err == X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT ||
       verify_err == X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT_LOCALLY ||
       verify_err == X509_V_ERR_UNABLE_TO_VERIFY_LEAF_SIGNATURE ||
       verify_err == X509_V_ERR_DEPTH_ZERO_SELF_SIGNED_CERT)) {
    for (int i = (int)sk_X509_num(chain) - 1; i >= 0; i--) {
      X509 *x = sk_X509_value(chain, (size_t)i);
      if (X509_cmp_time(X509_get0_notAfter(x), NULL) <= 0) {
        X509_STORE_CTX_set_error(ctx, X509_V_ERR_CERT_HAS_EXPIRED);
        break;
      } else if (X509_cmp_time(X509_get0_notBefore(x), NULL) > 0) {
        X509_STORE_CTX_set_error(ctx, X509_V_ERR_CERT_NOT_YET_VALID);
        break;
      }
    }
  }
  return ok;
}

static int us_x509_verify_chain_cb(X509_STORE_CTX *ctx, void *arg) {
  (void)arg;
  SSL *ssl = X509_STORE_CTX_get_ex_data(ctx, SSL_get_ex_data_X509_STORE_CTX_idx());
  int purpose = (ssl && SSL_is_server(ssl)) ? X509_PURPOSE_SSL_CLIENT : X509_PURPOSE_SSL_SERVER;
  return us_x509_verify_cert(ctx, purpose);
}

void us_ssl_ctx_reject_blocked_keys(SSL_CTX *ctx) {
  SSL_CTX_set_cert_verify_callback(ctx, us_x509_verify_chain_cb, NULL);
}

/* Drop the strdup'd passphrase. Called as soon as private-key load completes
 * (the only consumer of the passwd_cb), so the secret never outlives ctx
 * construction and SSL_CTX_free() is sufficient on every later path. Also
 * called on the build-error path before SSL_CTX_free. */
static void ssl_ctx_drop_passphrase(SSL_CTX *ctx) {
  void *password = SSL_CTX_get_default_passwd_cb_userdata(ctx);
  if (password) {
    us_free(password);
    SSL_CTX_set_default_passwd_cb_userdata(ctx, NULL);
  }
}

static void ssl_ctx_build_fail(SSL_CTX *ctx) {
  ssl_ctx_drop_passphrase(ctx);
  /* ex_data slot already set right after SSL_CTX_new, so the free_func will
   * decrement ssl_ctx_live on this SSL_CTX_free. */
  SSL_CTX_free(ctx);
}

/* BoringSSL's kVerifySignatureAlgorithms (ssl/extensions.cc) plus the two it leaves out and Node.js accepts. */
int us_ssl_ctx_set_verify_signature_algorithms(SSL_CTX *ctx) {
  static const uint16_t algorithms[] = {
      SSL_SIGN_ECDSA_SECP256R1_SHA256, SSL_SIGN_RSA_PSS_RSAE_SHA256, SSL_SIGN_RSA_PKCS1_SHA256,
      SSL_SIGN_ECDSA_SECP384R1_SHA384, SSL_SIGN_RSA_PSS_RSAE_SHA384, SSL_SIGN_RSA_PKCS1_SHA384,
      SSL_SIGN_RSA_PSS_RSAE_SHA512,    SSL_SIGN_RSA_PKCS1_SHA512,    SSL_SIGN_ED25519,
      SSL_SIGN_ECDSA_SECP521R1_SHA512, SSL_SIGN_RSA_PKCS1_SHA1,
  };
  return SSL_CTX_set_verify_algorithm_prefs(ctx, algorithms, sizeof(algorithms) / sizeof(algorithms[0]));
}

/* Exported for quic.c (lsquic configures ALPN/transport-params on the SSL_CTX
 * directly) and as the body of us_ssl_ctx_from_options. */
int us_alpn_select_cb(SSL *ssl, const unsigned char **out, unsigned char *outlen,
                             const unsigned char *in, unsigned int inlen, void *arg) {
  (void)arg;
  if (us_ssl_listener_ex_idx < 0) return SSL_TLSEXT_ERR_NOACK;
  struct us_listen_socket_t *ls = (struct us_listen_socket_t *)SSL_get_ex_data(ssl, us_ssl_listener_ex_idx);
  if (!ls || !ls->alpn || ls->alpn_length == 0) return SSL_TLSEXT_ERR_NOACK;
  if (SSL_select_next_proto((unsigned char **)out, outlen, ls->alpn, ls->alpn_length, in, inlen) == OPENSSL_NPN_NEGOTIATED) {
    return SSL_TLSEXT_ERR_OK;
  }
  return ls->alpn_required ? SSL_TLSEXT_ERR_ALERT_FATAL : SSL_TLSEXT_ERR_NOACK;
}

SSL_CTX *us_ssl_ctx_build_raw(struct us_bun_socket_context_options_t options,
                              enum create_bun_socket_error_t *err) {
  ERR_clear_error();

  SSL_CTX *ssl_context = SSL_CTX_new(TLS_method());
  atomic_fetch_add(&ssl_ctx_live, 1);
  /* Register the live-count free_func first thing so every exit (including
   * build_fail) balances. The packed reneg policy reuses the same slot. */
  SSL_CTX_set_ex_data(ssl_context, us_ssl_ctx_ex_idx(), NULL);
  uint64_t sid_id = (uint64_t)atomic_fetch_add(&ssl_ctx_sid_counter, 1);
  SSL_CTX_set_session_id_context(ssl_context, (const unsigned char *)&sid_id, sizeof(sid_id));

  /* Default options we rely on — changing these breaks the BIO logic. */
  SSL_CTX_set_read_ahead(ssl_context, 1);
  SSL_CTX_set_mode(ssl_context, SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER);
  SSL_CTX_set_min_proto_version(ssl_context, TLS1_2_VERSION);
  if (options.min_version) {
    SSL_CTX_set_min_proto_version(ssl_context, options.min_version);
  }
  if (options.max_version) {
    SSL_CTX_set_max_proto_version(ssl_context, options.max_version);
  }

  if (options.ssl_prefer_low_memory_usage) {
    SSL_CTX_set_mode(ssl_context, SSL_MODE_RELEASE_BUFFERS);
  }

  if (options.passphrase) {
#ifdef _WIN32
    SSL_CTX_set_default_passwd_cb_userdata(ssl_context, (void *)_strdup(options.passphrase));
#else
    SSL_CTX_set_default_passwd_cb_userdata(ssl_context, (void *)strdup(options.passphrase));
#endif
    SSL_CTX_set_default_passwd_cb(ssl_context, passphrase_cb);
  }

  if (options.cert_file_name) {
    if (SSL_CTX_use_certificate_chain_file(ssl_context, options.cert_file_name) != 1) {
      ssl_ctx_build_fail(ssl_context);
      return NULL;
    }
    if (options.key_file_name) {
      if (SSL_CTX_use_PrivateKey_file(ssl_context, options.key_file_name, SSL_FILETYPE_PEM) != 1) {
        ssl_ctx_build_fail(ssl_context);
        return NULL;
      }
    } else if (options.key && options.key_count > 0) {
      for (unsigned int i = 0; i < options.key_count; i++) {
        if (us_ssl_ctx_use_privatekey_content(ssl_context, options.key[i], SSL_FILETYPE_PEM) != 1) {
          ssl_ctx_build_fail(ssl_context);
          return NULL;
        }
      }
    }
  } else if (options.cert && options.cert_count > 0 && options.key && options.key_count > 0) {
    if (options.cert_count == 1 && options.key_count == 1) {
      if (us_ssl_ctx_use_certificate_chain(ssl_context, options.cert[0]) != 1 ||
          us_ssl_ctx_use_privatekey_content(ssl_context, options.key[0], SSL_FILETYPE_PEM) != 1 ||
          SSL_CTX_check_private_key(ssl_context) != 1) {
        ssl_ctx_build_fail(ssl_context);
        return NULL;
      }
    } else {
    struct parsed_cert_chain {
      X509 *leaf;
      STACK_OF(X509) *chain;
    };
    struct parsed_cert_chain *certs =
        (struct parsed_cert_chain *)calloc(options.cert_count, sizeof(struct parsed_cert_chain));
    EVP_PKEY **keys = (EVP_PKEY **)calloc(options.key_count, sizeof(EVP_PKEY *));
    int ok = (certs != NULL && keys != NULL);

    if (ok) {
      for (unsigned int i = 0; i < options.cert_count && ok; i++) {
        if (options.cert[i] == NULL) { ok = 0; break; }
        BIO *in = BIO_new_mem_buf(options.cert[i], strlen(options.cert[i]));
        if (!in) {
          OPENSSL_PUT_ERROR(SSL, ERR_R_BUF_LIB);
          ok = 0;
          break;
        }
        ERR_clear_error();
        certs[i].leaf = PEM_read_bio_X509_AUX(
            in, NULL, SSL_CTX_get_default_passwd_cb(ssl_context),
            SSL_CTX_get_default_passwd_cb_userdata(ssl_context));
        if (!certs[i].leaf) {
          OPENSSL_PUT_ERROR(SSL, ERR_R_PEM_LIB);
          ok = 0;
          BIO_free(in);
          break;
        }
        certs[i].chain = sk_X509_new_null();
        if (!certs[i].chain) {
          ok = 0;
          BIO_free(in);
          break;
        }
        X509 *ca = NULL;
        while ((ca = PEM_read_bio_X509(
                    in, NULL, SSL_CTX_get_default_passwd_cb(ssl_context),
                    SSL_CTX_get_default_passwd_cb_userdata(ssl_context))) != NULL) {
          if (!sk_X509_push(certs[i].chain, ca)) {
            X509_free(ca);
            ok = 0;
            break;
          }
        }
        if (ok) {
          uint32_t pem_err = ERR_peek_last_error();
          if (ERR_GET_LIB(pem_err) == ERR_LIB_PEM &&
              ERR_GET_REASON(pem_err) == PEM_R_NO_START_LINE) {
            ERR_clear_error();
          } else if (pem_err != 0) {
            ok = 0;
          }
        }
        BIO_free(in);
      }
    }

    if (ok) {
      for (unsigned int j = 0; j < options.key_count && ok; j++) {
        if (options.key[j] == NULL) { ok = 0; break; }
        BIO *in = BIO_new_mem_buf(options.key[j], strlen(options.key[j]));
        if (!in) {
          OPENSSL_PUT_ERROR(SSL, ERR_R_BUF_LIB);
          ok = 0;
          break;
        }
        ERR_clear_error();
        keys[j] = PEM_read_bio_PrivateKey(
            in, NULL, SSL_CTX_get_default_passwd_cb(ssl_context),
            SSL_CTX_get_default_passwd_cb_userdata(ssl_context));
        if (!keys[j]) {
          OPENSSL_PUT_ERROR(SSL, ERR_R_PEM_LIB);
          ok = 0;
        }
        BIO_free(in);
      }
    }

    if (ok) {
      for (unsigned int i = options.cert_count; i-- > 0; ) {
        EVP_PKEY *matched_key = NULL;
        for (unsigned int j = 0; j < options.key_count; j++) {
          if (X509_check_private_key(certs[i].leaf, keys[j]) == 1) {
            matched_key = keys[j];
            break;
          }
          ERR_clear_error();
        }
        if (!matched_key) {
          OPENSSL_PUT_ERROR(X509, X509_R_KEY_VALUES_MISMATCH);
          ok = 0;
          break;
        }
        size_t chain_len = sk_X509_num(certs[i].chain);
        size_t total = 1 + chain_len;
        CRYPTO_BUFFER **bufs = (CRYPTO_BUFFER **)calloc(total, sizeof(CRYPTO_BUFFER *));
        SSL_CREDENTIAL *cred = NULL;
        if (!bufs) {
          ok = 0;
        } else {
          for (size_t k = 0; k < total; k++) {
            X509 *x = (k == 0) ? certs[i].leaf : sk_X509_value(certs[i].chain, k - 1);
            unsigned char *der = NULL;
            int der_len = i2d_X509(x, &der);
            if (der_len < 0 || !der) {
              ok = 0;
              break;
            }
            bufs[k] = CRYPTO_BUFFER_new(der, (size_t)der_len, NULL);
            OPENSSL_free(der);
            if (!bufs[k]) {
              ok = 0;
              break;
            }
          }
          if (ok) {
            cred = SSL_CREDENTIAL_new_x509();
            if (!cred ||
                SSL_CREDENTIAL_set1_cert_chain(cred, bufs, total) != 1 ||
                SSL_CREDENTIAL_set1_private_key(cred, matched_key) != 1 ||
                SSL_CTX_add1_credential(ssl_context, cred) != 1) {
              ok = 0;
            } else {
              us_ex_idx_ensure();
              if (us_cred_x509_ex_idx >= 0) {
                X509_up_ref(certs[i].leaf);
                if (SSL_CREDENTIAL_set_ex_data(cred, us_cred_x509_ex_idx, certs[i].leaf) != 1) {
                  X509_free(certs[i].leaf);
                }
              }
              SSL_CTX_set_info_callback(ssl_context, us_ssl_info_cb);
            }
          }
        }
        if (cred) SSL_CREDENTIAL_free(cred);
        if (bufs) {
          for (size_t k = 0; k < total; k++) {
            if (bufs[k]) CRYPTO_BUFFER_free(bufs[k]);
          }
          free(bufs);
        }
        if (!ok) break;
      }
    }

    if (certs) {
      for (unsigned int i = 0; i < options.cert_count; i++) {
        X509_free(certs[i].leaf);
        sk_X509_pop_free(certs[i].chain, X509_free);
      }
      free(certs);
    }
    if (keys) {
      for (unsigned int j = 0; j < options.key_count; j++) {
        EVP_PKEY_free(keys[j]);
      }
      free(keys);
    }
    if (!ok) {
      ssl_ctx_build_fail(ssl_context);
      return NULL;
    }
    }
  } else {
    if (options.cert && options.cert_count > 0) {
      for (unsigned int i = 0; i < options.cert_count; i++) {
        if (us_ssl_ctx_use_certificate_chain(ssl_context, options.cert[i]) != 1) {
          ssl_ctx_build_fail(ssl_context);
          return NULL;
        }
      }
    }
    if (options.key_file_name) {
      if (SSL_CTX_use_PrivateKey_file(ssl_context, options.key_file_name, SSL_FILETYPE_PEM) != 1) {
        ssl_ctx_build_fail(ssl_context);
        return NULL;
      }
    } else if (options.key && options.key_count > 0) {
      for (unsigned int i = 0; i < options.key_count; i++) {
        if (us_ssl_ctx_use_privatekey_content(ssl_context, options.key[i], SSL_FILETYPE_PEM) != 1) {
          ssl_ctx_build_fail(ssl_context);
          return NULL;
        }
      }
    }
  }
  /* passwd_cb is only consulted by SSL_CTX_use_PrivateKey* above; the secret
   * is dead now. Dropping it here means SSL_CTX_free() is sufficient cleanup
   * everywhere downstream — no special "owner" path. */
  ssl_ctx_drop_passphrase(ssl_context);

  if (options.ca_file_name) {
    SSL_CTX_set_cert_store(ssl_context, us_get_default_ca_store());

    STACK_OF(X509_NAME) *ca_list = SSL_load_client_CA_file(options.ca_file_name);
    if (ca_list == NULL) {
      *err = CREATE_BUN_SOCKET_ERROR_LOAD_CA_FILE;
      ssl_ctx_build_fail(ssl_context);
      return NULL;
    }
    SSL_CTX_set_client_CA_list(ssl_context, ca_list);
    if (SSL_CTX_load_verify_locations(ssl_context, options.ca_file_name, NULL) != 1) {
      *err = CREATE_BUN_SOCKET_ERROR_INVALID_CA_FILE;
      ssl_ctx_build_fail(ssl_context);
      return NULL;
    }
    if (options.request_cert) {
      SSL_CTX_set_verify(ssl_context,
          options.reject_unauthorized
              ? (SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT)
              : SSL_VERIFY_PEER,
          us_verify_callback);
    }

  } else if (options.ca) {
    X509_STORE *cert_store = X509_STORE_new();
    if (cert_store == NULL) {
      *err = CREATE_BUN_SOCKET_ERROR_INVALID_CA;
      ssl_ctx_build_fail(ssl_context);
      return NULL;
    }
    SSL_CTX_set_cert_store(ssl_context, cert_store);
    for (unsigned int i = 0; i < options.ca_count; i++) {
      if (!add_ca_cert_to_ctx_store(ssl_context, options.ca[i], cert_store)) {
        *err = CREATE_BUN_SOCKET_ERROR_INVALID_CA;
        ERR_clear_error();
        ssl_ctx_build_fail(ssl_context);
        return NULL;
      }
      ERR_clear_error();
    }
    if (options.request_cert) {
      SSL_CTX_set_verify(ssl_context,
          options.reject_unauthorized
              ? (SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT)
              : SSL_VERIFY_PEER,
          us_verify_callback);
    }
  } else if (options.request_cert || (options.crl && options.crl_count > 0) || options.allow_partial_trust_chain) {
    SSL_CTX_set_cert_store(ssl_context, us_get_default_ca_store());
    if (options.request_cert) {
      SSL_CTX_set_verify(ssl_context,
          options.reject_unauthorized ? (SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT)
                                      : SSL_VERIFY_PEER,
          us_verify_callback);
    }
  } else {
    X509_STORE *shared_store = us_get_shared_default_ca_store();
    if (shared_store) SSL_CTX_set_cert_store(ssl_context, shared_store);
  }

  if (options.crl && options.crl_count > 0) {
    X509_STORE *crl_store = SSL_CTX_get_cert_store(ssl_context);
    if (crl_store == NULL) {
      crl_store = us_get_default_ca_store();
      SSL_CTX_set_cert_store(ssl_context, crl_store);
    }
    for (unsigned int i = 0; i < options.crl_count; i++) {
      if (!add_crl_to_ctx_store(ssl_context, options.crl[i], crl_store)) {
        *err = CREATE_BUN_SOCKET_ERROR_INVALID_CRL;
        ERR_clear_error();
        ssl_ctx_build_fail(ssl_context);
        return NULL;
      }
      ERR_clear_error();
    }
    X509_STORE_set_flags(crl_store, X509_V_FLAG_CRL_CHECK | X509_V_FLAG_CRL_CHECK_ALL);
  }

  if (options.dh_params_file_name) {
    DH *dh_2048 = NULL;
    FILE *paramfile = fopen(options.dh_params_file_name, "r");
    if (paramfile) {
      dh_2048 = PEM_read_DHparams(paramfile, NULL, NULL, NULL);
      fclose(paramfile);
    } else {
      ssl_ctx_build_fail(ssl_context);
      return NULL;
    }
    if (dh_2048 == NULL) {
      ssl_ctx_build_fail(ssl_context);
      return NULL;
    }
    const long set_tmp_dh = SSL_CTX_set_tmp_dh(ssl_context, dh_2048);
    DH_free(dh_2048);
    if (set_tmp_dh != 1) {
      ssl_ctx_build_fail(ssl_context);
      return NULL;
    }
  }

  if (options.ssl_ciphers) {
    if (!SSL_CTX_set_cipher_list(ssl_context, options.ssl_ciphers)) {
      unsigned long ssl_err = ERR_get_error();
      if (!(strlen(options.ssl_ciphers) == 0 && ERR_GET_REASON(ssl_err) == SSL_R_NO_CIPHER_MATCH)) {
        *err = CREATE_BUN_SOCKET_ERROR_INVALID_CIPHERS;
        ssl_ctx_build_fail(ssl_context);
        return NULL;
      }
      ERR_clear_error();
    }
  } else {
    if (!SSL_CTX_set_cipher_list(ssl_context, DEFAULT_CIPHER_LIST)) {
      ssl_ctx_build_fail(ssl_context);
      return NULL;
    }
  }

  if (options.sigalgs) {
    if (!SSL_CTX_set1_sigalgs_list(ssl_context, options.sigalgs)) {
      *err = CREATE_BUN_SOCKET_ERROR_INVALID_CIPHERS;
      ssl_ctx_build_fail(ssl_context);
      return NULL;
    }
  } else {
    us_ssl_ctx_set_verify_signature_algorithms(ssl_context);
  }

  if (options.ecdh_curve && options.ecdh_curve[0] != '\0' && strcmp(options.ecdh_curve, "auto") != 0) {
    if (!SSL_CTX_set1_groups_list(ssl_context, options.ecdh_curve)) {
      *err = CREATE_BUN_SOCKET_ERROR_INVALID_ECDH_CURVE;
      ssl_ctx_build_fail(ssl_context);
      return NULL;
    }
  } else {
    SSL_CTX_set1_groups_list(ssl_context, "X25519MLKEM768:X25519:P-256:P-384");
  }

  if (options.secure_options) {
    SSL_CTX_set_options(ssl_context, options.secure_options);
  }

  if (options.allow_partial_trust_chain) {
    X509_STORE *partial_store = SSL_CTX_get_cert_store(ssl_context);
    if (partial_store) {
      X509_STORE_set_flags(partial_store, X509_V_FLAG_PARTIAL_CHAIN);
    }
    X509_VERIFY_PARAM_set_flags(SSL_CTX_get0_param(ssl_context), X509_V_FLAG_PARTIAL_CHAIN);
  }

  SSL_CTX_clear_mode(ssl_context, SSL_MODE_NO_AUTO_CHAIN);
  SSL_CTX_set_session_cache_mode(ssl_context, SSL_SESS_CACHE_BOTH);
  if (options.session_timeout > 0) {
    SSL_CTX_set_timeout(ssl_context, options.session_timeout);
    SSL_CTX_set_session_psk_dhe_timeout(ssl_context, options.session_timeout);
  }
  SSL_CTX_sess_set_new_cb(ssl_context, us_ssl_new_session_cb);
  SSL_CTX_set_alpn_select_cb(ssl_context, us_alpn_select_cb, NULL);
  us_ssl_ctx_reject_blocked_keys(ssl_context);

  return ssl_context;
}

SSL_CTX *us_ssl_ctx_from_options(struct us_bun_socket_context_options_t options,
                                 enum create_bun_socket_error_t *err) {
  SSL_CTX *ctx = us_ssl_ctx_build_raw(options, err);
  if (!ctx) return NULL;

  /* SecureContext is mode-neutral (Node lets one back both tls.connect and
   * tls.createServer), so we can't bake client-vs-server into the CTX. CTX
   * verify_mode comes purely from options (ca/request_cert/reject_unauthorized)
   * in build_raw — for a server that decides whether CertificateRequest is
   * sent, so we MUST NOT force VERIFY_PEER here. The per-SSL client override
   * (verify mode + trust store) lives in us_internal_ssl_attach. */

  /* Reneg policy is the only Bun-specific config BoringSSL has nowhere to
   * store. Packed into one ex_data slot (no malloc; the void* IS the value)
   * so it dies with the SSL_CTX refcount. The slot was already registered in
   * build_raw for the live counter; this just overwrites its NULL value. */
  if (options.client_renegotiation_limit || options.client_renegotiation_window) {
    SSL_CTX_set_ex_data(ctx, us_ssl_ctx_ex_idx(),
        US_RENEG_PACK(options.client_renegotiation_limit,
                      options.client_renegotiation_window));
  }

  return ctx;
}

/* SSL_CTX's own refcount IS the refcount; SSL_new() takes one more per socket
 * internally, so a socket outlives its SecureContext without help from us.
 * Exported so context.c / socket.c stay free of OpenSSL headers. */
void us_internal_ssl_ctx_up_ref(SSL_CTX *p) {
  if (p) SSL_CTX_up_ref(p);
}
void us_internal_ssl_ctx_unref(SSL_CTX *p) {
  if (p) SSL_CTX_free(p);
}

/* ── Per-socket SSL attach/detach ────────────────────────────────────────── */

void us_internal_ssl_attach(struct us_socket_t *s, SSL_CTX *ctx,
                            int is_client, const char *sni,
                            struct us_listen_socket_t *listener) {
  us_internal_init_loop_ssl_data(s->group->loop);
  struct loop_ssl_data *loop_ssl_data = (struct loop_ssl_data *)s->group->loop->data.ssl_data;

  SSL *ssl = SSL_new(ctx);
  SSL_set_bio(ssl, loop_ssl_data->shared_rbio, loop_ssl_data->shared_wbio);
  BIO_up_ref(loop_ssl_data->shared_rbio);
  BIO_up_ref(loop_ssl_data->shared_wbio);

  /* renegotiation: ssl_renegotiate_explicit lets us bound it on the client
   * (issues #6197/#5363); never on the server (DoS vector). */
  us_ex_idx_ensure();
  SSL_set_ex_data(ssl, us_ssl_socket_ex_idx, s);

  if (is_client) {
    SSL_set_renegotiate_mode(ssl, ssl_renegotiate_explicit);
    SSL_set_connect_state(ssl);
    SSL_set_session_id_context(ssl, NULL, 0);
    if (sni) SSL_set_tlsext_host_name(ssl, sni);
    /* The CTX is mode-neutral and may have verify_mode == NONE (no
     * ca/requestCert in options). Clients must always run verification so
     * verify_error is populated for the JS rejectUnauthorized check — but
     * setting VERIFY_PEER on the CTX would make a server using the same
     * SecureContext send CertificateRequest. SSL_set_verify scopes the mode to
     * this socket; SSL_set0_verify_cert_store gives it the process-shared root
     * bundle without touching the CTX (servers using the same CTX never pay
     * the ~150-root build). us_verify_callback returns 1 so the handshake
     * never aborts here — JS reads verify_error and decides. */
    if (SSL_CTX_get_verify_mode(ctx) == SSL_VERIFY_NONE) {
      SSL_set_verify(ssl, SSL_VERIFY_PEER, us_verify_callback);
      X509_STORE *ctx_store = SSL_CTX_get_cert_store(ctx);
      if (!ctx_store) {
        X509_STORE *roots = us_get_shared_default_ca_store();
        if (roots) SSL_set0_verify_cert_store(ssl, roots);
      }
    }
  } else {
    SSL_set_accept_state(ssl);
    SSL_set_renegotiate_mode(ssl, ssl_renegotiate_never);
    SSL_set_ex_data(ssl, us_ssl_listener_ex_idx, listener);
    if (listener && listener->sni) {
      listener->sni->refs++;
      SSL_set_ex_data(ssl, us_ssl_sni_ex_idx, listener->sni);
    }
  }

  s->ssl = ssl;
  s->ssl_handshake_state = HANDSHAKE_PENDING;
  s->ssl_write_wants_read = 0;
  s->ssl_read_wants_write = 0;
  s->ssl_fatal_error = 0;
  s->ssl_raw_tap = 0;
  s->ssl_is_server = is_client ? 0 : 1;
  s->ssl_io_depth = 0;
  s->ssl_detach_pending = 0;
  s->ssl_received_eof = 0;
  s->ssl_has_spill = 0;
  s->ssl_shutdown_pending = 0;
  s->ssl_sni_state = 0;
  s->ssl_sni_selected = 0;
  s->ssl_close_pending = 0;
  s->ssl_deferred_close = 0;
  s->ssl_deferred_close_code = 0;
  s->ssl_defer_handshake_write = 0;
  s->ssl_handshake_corked = 0;
  s->ssl_in_open = 0;
  s->ssl_deferred_end = 0;
}

void us_internal_ssl_detach(struct us_socket_t *s) {
  if (s->ssl) {
    if (s->ssl_io_depth > 0) {
      s->ssl_detach_pending = 1;
      return;
    }
    if (us_ssl_socket_ex_idx >= 0) {
      SSL_set_ex_data(s_ssl(s), us_ssl_socket_ex_idx, NULL);
    }
    SSL_free(s_ssl(s));
    s->ssl = NULL;
    s->ssl_detach_pending = 0;
    s->ssl_has_spill = 0;
    s->ssl_shutdown_pending = 0;
    s->ssl_close_pending = 0;
    s->ssl_deferred_close = 0;
    s->ssl_deferred_close_code = 0;
    s->ssl_defer_handshake_write = 0;
    s->ssl_handshake_corked = 0;
    s->ssl_in_open = 0;
    if (s->ssl_deferred_end) {
      s->ssl_deferred_end = 0;
      struct loop_ssl_data *ld = (struct loop_ssl_data *)s->group->loop->data.ssl_data;
      if (ld) {
        for (size_t i = 0; i < ld->deferred_ends_len; i++) {
          if (ld->deferred_ends[i] == s) {
            ld->deferred_ends[i] = NULL;
            break;
          }
        }
      }
    }
  }
}

/* ── Verify error reporting ──────────────────────────────────────────────── */

const char *us_X509_error_code(long err) {
  const char *code = "UNSPECIFIED";
#define CASE_X509_ERR(CODE) case X509_V_ERR_##CODE: code = #CODE; break;
  switch (err) {
    CASE_X509_ERR(UNABLE_TO_GET_ISSUER_CERT)
    CASE_X509_ERR(UNABLE_TO_GET_CRL)
    CASE_X509_ERR(UNABLE_TO_DECRYPT_CERT_SIGNATURE)
    CASE_X509_ERR(UNABLE_TO_DECRYPT_CRL_SIGNATURE)
    CASE_X509_ERR(UNABLE_TO_DECODE_ISSUER_PUBLIC_KEY)
    CASE_X509_ERR(CERT_SIGNATURE_FAILURE)
    CASE_X509_ERR(CRL_SIGNATURE_FAILURE)
    CASE_X509_ERR(CERT_NOT_YET_VALID)
    CASE_X509_ERR(CERT_HAS_EXPIRED)
    CASE_X509_ERR(CRL_NOT_YET_VALID)
    CASE_X509_ERR(CRL_HAS_EXPIRED)
    CASE_X509_ERR(ERROR_IN_CERT_NOT_BEFORE_FIELD)
    CASE_X509_ERR(ERROR_IN_CERT_NOT_AFTER_FIELD)
    CASE_X509_ERR(ERROR_IN_CRL_LAST_UPDATE_FIELD)
    CASE_X509_ERR(ERROR_IN_CRL_NEXT_UPDATE_FIELD)
    CASE_X509_ERR(OUT_OF_MEM)
    CASE_X509_ERR(DEPTH_ZERO_SELF_SIGNED_CERT)
    CASE_X509_ERR(SELF_SIGNED_CERT_IN_CHAIN)
    CASE_X509_ERR(UNABLE_TO_GET_ISSUER_CERT_LOCALLY)
    CASE_X509_ERR(UNABLE_TO_VERIFY_LEAF_SIGNATURE)
    CASE_X509_ERR(CERT_CHAIN_TOO_LONG)
    CASE_X509_ERR(CERT_REVOKED)
    CASE_X509_ERR(INVALID_CA)
    CASE_X509_ERR(PATH_LENGTH_EXCEEDED)
    CASE_X509_ERR(INVALID_PURPOSE)
    CASE_X509_ERR(CERT_UNTRUSTED)
    CASE_X509_ERR(CERT_REJECTED)
    CASE_X509_ERR(HOSTNAME_MISMATCH)
  }
#undef CASE_X509_ERR
  return code;
}

static long us_internal_verify_peer_certificate(const SSL *ssl, long def) {
  if (!ssl) return def;
  long err = def;
  X509 *peer_cert = SSL_get_peer_certificate(ssl);
  if (peer_cert) {
    X509_free(peer_cert);
    err = SSL_get_verify_result(ssl);
  } else {
    if (SSL_is_server(ssl) && !(SSL_get_verify_mode(ssl) & SSL_VERIFY_PEER)) {
      return X509_V_OK;
    }
    if (!SSL_is_server(ssl)) {
      const SSL_CIPHER *curr_cipher = SSL_get_current_cipher(ssl);
      if (curr_cipher && SSL_CIPHER_get_auth_nid(curr_cipher) == NID_auth_psk)
        return X509_V_OK;
    }
  }
  return err;
}

struct us_bun_verify_error_t us_ssl_socket_verify_error_from_ssl(SSL *ssl) {
  long x509_verify_error =
      us_internal_verify_peer_certificate(ssl, X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT);
  if (x509_verify_error == X509_V_OK)
    return (struct us_bun_verify_error_t){.error = 0, .code = NULL, .reason = NULL};
  const char *reason = X509_verify_cert_error_string(x509_verify_error);
  const char *code = us_X509_error_code(x509_verify_error);
  return (struct us_bun_verify_error_t){.error = x509_verify_error, .code = code, .reason = reason};
}

struct us_bun_verify_error_t us_internal_ssl_verify_error(struct us_socket_t *s) {
  if (!s->ssl || !s_ssl(s) || us_socket_is_closed(s)) {
    return (struct us_bun_verify_error_t){.error = 0, .code = NULL, .reason = NULL};
  }
  return us_ssl_socket_verify_error_from_ssl(s_ssl(s));
}

/* Appends the unread rest of the read window to what `s` already holds. Returns 0 if that's more than US_SSL_SNI_HELD_MAX. */
static int ssl_hold_input(struct us_socket_t *s, struct loop_ssl_data *loop_ssl_data) {
  unsigned int length = loop_ssl_data->ssl_read_input_length;
  us_ex_idx_ensure();
  struct us_ssl_held_t *prev = (struct us_ssl_held_t *)SSL_get_ex_data(s_ssl(s), us_ssl_sni_held_ex_idx);
  unsigned int held = prev ? prev->length : 0;
  if (length > US_SSL_SNI_HELD_MAX - held) return 0;
  struct us_ssl_held_t *next = (struct us_ssl_held_t *)us_realloc(prev, sizeof(struct us_ssl_held_t) + held + length);
  if (!next) return 0;
  memcpy(next->data + held, loop_ssl_data->ssl_read_input + loop_ssl_data->ssl_read_input_offset, length);
  next->length = held + length;
  SSL_set_ex_data(s_ssl(s), us_ssl_sni_held_ex_idx, next);
  loop_ssl_data->ssl_read_input_length = 0;
  return 1;
}

unsigned int us_ssl_sni_held_max(void) {
  return US_SSL_SNI_HELD_MAX;
}

void us_ssl_prepare_renegotiate(SSL *ssl) {
  if (!ssl) return;
  us_ex_idx_ensure();
  if (!SSL_get_ex_data(ssl, us_ssl_psk_ex_idx)) {
    SSL_set_psk_client_callback(ssl, NULL);
  }
}

static unsigned int us_psk_ask(SSL *ssl, const char *peer_name, char *identity, unsigned int identity_size,
                               uint8_t *psk, unsigned int psk_size) {
  struct us_socket_t *s = (us_ssl_socket_ex_idx >= 0)
      ? (struct us_socket_t *)SSL_get_ex_data(ssl, us_ssl_socket_ex_idx)
      : NULL;
  struct loop_ssl_data *loop_ssl_data = (s && s->group && s->group->loop)
      ? (struct loop_ssl_data *)s->group->loop->data.ssl_data
      : NULL;
  char *saved_input = NULL;
  unsigned int saved_length = 0;
  unsigned int saved_offset = 0;
  struct us_socket_t *saved_socket = NULL;
  if (loop_ssl_data) {
    saved_input = loop_ssl_data->ssl_read_input;
    saved_length = loop_ssl_data->ssl_read_input_length;
    saved_offset = loop_ssl_data->ssl_read_input_offset;
    saved_socket = loop_ssl_data->ssl_socket;
    loop_ssl_data->ssl_read_input_length = 0;
    loop_ssl_data->ssl_read_input_offset = 0;
  }
  unsigned int length = us_dispatch_psk(ssl, peer_name, identity, identity_size, psk, psk_size);
  if (loop_ssl_data) {
    loop_ssl_data->ssl_read_input = saved_input;
    loop_ssl_data->ssl_read_input_length = saved_length;
    loop_ssl_data->ssl_read_input_offset = saved_offset;
    loop_ssl_data->ssl_socket = saved_socket;
  }
  return length;
}

static unsigned int us_psk_client_cb(SSL *ssl, const char *hint, char *identity, unsigned int identity_size,
                                     uint8_t *psk, unsigned int psk_size) {
  us_ex_idx_ensure();
  struct us_ssl_psk_t *answer = (struct us_ssl_psk_t *)SSL_get_ex_data(ssl, us_ssl_psk_ex_idx);
  if (!answer) {
    answer = (struct us_ssl_psk_t *)us_calloc(1, sizeof(*answer));
    if (!answer) return 0;
    answer->length = us_psk_ask(ssl, hint, answer->identity, sizeof(answer->identity), answer->key, sizeof(answer->key));
    if (SSL_set_ex_data(ssl, us_ssl_psk_ex_idx, answer) != 1) {
      OPENSSL_cleanse(answer->key, sizeof(answer->key));
      us_free(answer);
      return 0;
    }
  }
  if (answer->length > psk_size || OPENSSL_strlcpy(identity, answer->identity, identity_size) >= identity_size) return 0;
  memcpy(psk, answer->key, answer->length);
  return answer->length;
}

static unsigned int us_psk_server_cb(SSL *ssl, const char *identity, uint8_t *psk, unsigned int psk_size) {
  return us_psk_ask(ssl, identity, NULL, 0, psk, psk_size);
}

int us_ssl_on_psk(SSL *ssl, const char *identity_hint) {
  if (!ssl) return 0;
  us_ex_idx_ensure();
  if (!SSL_is_server(ssl)) {
    SSL_set_psk_client_callback(ssl, us_psk_client_cb);
    return 1;
  }
  if (!SSL_use_psk_identity_hint(ssl, identity_hint)) {
    ERR_clear_error();
    return 0;
  }
  SSL_set_psk_server_callback(ssl, us_psk_server_cb);
  return 1;
}

/* ── Handshake state machine ─────────────────────────────────────────────── */

/* The on_handshake callback runs JS which may us_socket_close(s) — that frees
 * s->ssl. Every caller MUST check ssl_gone(s) immediately after this returns
 * and bail before touching s->ssl again. */
static void ssl_trigger_handshake(struct us_socket_t *s, int success) {
  s->ssl_handshake_state = HANDSHAKE_COMPLETED;
  struct us_bun_verify_error_t verify_error = us_internal_ssl_verify_error(s);
  us_dispatch_handshake(s, success, verify_error);
  if (!us_socket_is_closed(s) && s_ssl(s) != NULL && s->ssl_handshake_corked) {
    s->ssl_handshake_corked = 0;
    if (s->ssl_has_spill) {
      ssl_flush_spill(s);
    }
  }
  if (success && !us_socket_is_closed(s) && s_ssl(s) != NULL &&
      !us_internal_ssl_is_shut_down(s) && SSL_is_server(s_ssl(s)) &&
      SSL_version(s_ssl(s)) >= TLS1_3_VERSION) {
    ssl_set_loop_data(s);
    SSL_write(s_ssl(s), "", 0);
  }
}

static void ssl_trigger_handshake_econnreset(struct us_socket_t *s) {
  s->ssl_handshake_state = HANDSHAKE_COMPLETED;
  struct us_bun_verify_error_t verify_error = {
      .error = -46, .code = "ECONNRESET",
      .reason = "Client network socket disconnected before secure TLS connection was established"};
  us_dispatch_handshake(s, 0, verify_error);
}

/* True once a re-entrant us_socket_close() has run inside a dispatch. Any
 * `s->ssl` is NULL at that point. */
static inline int ssl_gone(struct us_socket_t *s) {
  return us_socket_is_closed(s) || s->ssl == NULL || s->ssl_detach_pending;
}

static void ssl_flush_write_bio(struct us_socket_t *s) {
  if (ssl_gone(s) || !s_ssl(s)) return;
  BIO *wbio = SSL_get_wbio(s_ssl(s));
  if (!wbio) return;
  ssl_set_loop_data(s);
  (void)BIO_flush(wbio);
  int pending = BIO_pending(wbio);
  while (pending > 0) {
    char buf[1024];
    int to_read = pending > (int)sizeof(buf) ? (int)sizeof(buf) : pending;
    int n = BIO_read(wbio, buf, to_read);
    if (n <= 0) break;
    int written = us_socket_raw_write(s, buf, n);
    if (written <= 0) break;
    pending = BIO_pending(wbio);
  }
}

static unsigned long ssl_peek_protocol_error(void) {
  unsigned long last = ERR_peek_last_error();
  if (last != 0 && ERR_GET_LIB(last) == ERR_LIB_SSL &&
      ERR_GET_REASON(last) == SSL_R_HANDSHAKE_FAILURE_ON_CLIENT_HELLO) {
    unsigned long first = ERR_peek_error();
    if (first != 0 && ERR_GET_LIB(first) == ERR_LIB_SSL) return first;
  }
  if (last != 0 && ERR_GET_LIB(last) == ERR_LIB_SSL) return last;
  return ERR_peek_error();
}

static void ssl_finish_pending_close(struct us_socket_t *s) {
  s->ssl_close_pending = 0;
  s->ssl_deferred_close = 0;
  s->ssl_fatal_error = 1;
  if (s->ssl_handshake_state == HANDSHAKE_PENDING) {
    ssl_trigger_handshake_econnreset(s);
    if (ssl_gone(s)) return;
  }
  us_internal_socket_close_raw(s, LIBUS_SOCKET_CLOSE_CODE_FAST_SHUTDOWN, NULL);
}

static void ssl_dispatch_protocol_error(struct us_socket_t *s, unsigned long ssl_err) {
  char msg[256];
  char code[128];
  ERR_error_string_n(ssl_err, msg, sizeof(msg));
  const char *reason = ERR_reason_error_string(ssl_err);
  if (reason && strcmp(reason, "NO_RENEGOTIATION") == 0) {
    snprintf(code, sizeof(code), "EPROTO");
  } else if (reason) {
    snprintf(code, sizeof(code), "ERR_SSL_%s", reason);
  } else {
    snprintf(code, sizeof(code), "EPROTO");
  }
  us_dispatch_ssl_error(s, code, msg);
}

static int ssl_renegotiate(struct us_socket_t *s) {
  /* Server-forced renegotiation (HelloRequest -> SSL_ERROR_WANT_RENEGOTIATE).
   * Enforce the per-context policy (default 3 per 600s, Node's
   * CLIENT_RENEG_LIMIT/CLIENT_RENEG_WINDOW) before re-entering a full
   * handshake — otherwise a malicious server can pin a core with
   * back-to-back renegotiations. limit == 0 disables renegotiation; window
   * == 0 means the per-connection counter never resets. Returning 0 makes
   * the caller treat this as SSL_ERROR_SSL and close the connection. */
  uint32_t limit, window;
  us_reneg_policy(s_ssl(s), &limit, &window);
  struct us_ssl_reneg_state_t *st = us_reneg_state(s_ssl(s));
  if (!st) {
    return 0;
  }
  /* Wall-clock time can step backwards (NTP, manual adjustment); the
   * unsigned subtraction below would underflow and reset the window every
   * time. Only treat the window as elapsed when time has moved forward. */
  uint64_t now_ms = (uint64_t)time(NULL) * 1000;
  if (st->count == 0 ||
      (window && now_ms >= st->window_start_ms &&
       now_ms - st->window_start_ms >= (uint64_t)window * 1000)) {
    st->window_start_ms = now_ms;
    st->count = 0;
  }
  if (st->count >= limit) {
    return 0;
  }
  st->count++;
  /* No JS runs inside a handshake on an established session: with no key to use again, the PSK suites aren't offered. */
  us_ssl_prepare_renegotiate(s_ssl(s));
  if (!SSL_renegotiate(s_ssl(s))) {
    return 0;
  }
  s->ssl_handshake_state = HANDSHAKE_RENEGOTIATION_PENDING;
  return 1;
}

/* Returns 1 if shutdown is complete (or impossible) and the TCP socket may be
 * closed; 0 if we sent close_notify but must wait for the peer's. */
static int ssl_handle_shutdown(struct us_socket_t *s) {
    if (!s->ssl || us_internal_ssl_is_shut_down(s) || s->ssl_fatal_error || !SSL_is_init_finished(s_ssl(s)))
    return 1;

  int state = SSL_get_shutdown(s_ssl(s));
  int sent_shutdown = state & SSL_SENT_SHUTDOWN;
  int received_shutdown = state & SSL_RECEIVED_SHUTDOWN;
  if (!sent_shutdown || !received_shutdown) {
    ssl_set_loop_data(s);
    ssl_flush_spill(s);
    if (s->ssl_has_spill) {
      s->ssl_deferred_close = 1;
      return 0;
    }
    int ret = SSL_shutdown(s_ssl(s));
    if (ret < 0) {
      int err = SSL_get_error(s_ssl(s), ret);
      if (err == SSL_ERROR_SSL || err == SSL_ERROR_SYSCALL) {
        ERR_clear_error();
        s->ssl_fatal_error = 1;
        return 1;
      }
      if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE) {
        /* The close_notify could not be flushed (BIO write failed: kernel
         * buffer full or peer already gone). There is no retry path —
         * SSL_SENT_SHUTDOWN is already set, so on_writable/on_data
         * short-circuit through is_shut_down and never re-dispatch the
         * alert. Returning 0 here would keep s->ssl (and BoringSSL's
         * write_buffer holding the encoded alert) alive until the next
         * socket event, which may never arrive — observed as an LSan
         * leak in node-https-checkServerIdentity.test.ts when the child
         * exits right after server.close(). The deferred-close contract
         * documented in us_internal_ssl_close only applies to the
         * SSL_shutdown()==0 case where the alert *was* flushed; here it
         * never went out, so close now. */
        return 1;
      }
      s->ssl_fatal_error = 1;
      return 1;
    }
    return ret == 1 || s->ssl_received_eof;
  }
  return 1;
}

static void ssl_send_lingering_fin(struct us_socket_t *s) {
  if (!s->lingering || s->ssl_has_spill || s->ssl_close_sent_fin) return;
  s->ssl_close_sent_fin = 1;
  us_internal_socket_raw_shutdown(s);
}

struct us_socket_t *us_internal_ssl_close(struct us_socket_t *s, int code, void *reason) {
  /* SEMI_SOCKET never connected — SSL was attached eagerly on the fast-path
   * connect, but no bytes were ever exchanged. Firing on_handshake(0) here
   * lands in JS after onConnectError already tore down `this`/its handlers. */
  if (ssl_gone(s) || (us_internal_poll_type(&s->p) & POLL_TYPE_KIND_MASK) == POLL_TYPE_SEMI_SOCKET) {
    return us_internal_socket_close_raw(s, code, reason);
  }
  if (s->ssl_io_depth > 0) {
    s->ssl_close_pending = 1;
    return s;
  }
  ssl_set_loop_data(s);
  ssl_update_handshake(s);
  if (ssl_gone(s)) return s;

  if (s->ssl_handshake_state == HANDSHAKE_PENDING && !s->ssl_fatal_error) {
    /* Surface ECONNRESET-style handshake failure exactly once so callers
     * (fetch, sockets) don't each have to check on_close themselves. */
    ssl_trigger_handshake_econnreset(s);
    if (ssl_gone(s)) return s;
  }

  /* code != 0 (forceful — `_destroy()` / `_handle.close()` / abort): send
   * close_notify best-effort and raw-close now. The Zig destroy path detaches
   * + poll_ref.unref() right after, so deferring would orphan the us_socket_t.
   *
   * code == 0 (graceful — `end()` → markInactive → closeAndDetach(.normal)):
   * send close_notify and DEFER the fd close until the peer replies. The
   * graceful path keeps `poll_ref` held until onClose runs, so the loop stays
   * alive to receive the peer's close_notify/FIN; raw-closing here would let
   * the client resolve `close` before the server has even seen our Finished
   * under low-prio fan-out (connectionListener race). The actual raw-close
   * happens via on_end/ZERO_RETURN re-entering this function with
   * SSL_SENT_SHUTDOWN already set (ssl_handle_shutdown then returns 1). */
  if (s->ssl_handshake_corked) {
    s->ssl_handshake_corked = 0;
    ssl_discard_spill(s);
    s->ssl_fatal_error = 1;
  }
  if (code == LIBUS_SOCKET_CLOSE_CODE_CLEAN_SHUTDOWN &&
      !reason && !s->ssl_deferred_close && !s->ssl_fatal_error && !us_socket_is_closed(s)) {
    if (s->ssl_has_spill && !ssl_flush_spill(s)) {
      s->ssl_deferred_close = 1;
      s->ssl_deferred_close_code = (unsigned char)code;
      return s;
    }
  } else if (code == LIBUS_SOCKET_CLOSE_CODE_CLEAN_SHUTDOWN && !reason && s->ssl_deferred_close && !s->ssl_fatal_error) {
    return s;
  } else if (code != LIBUS_SOCKET_CLOSE_CODE_CLEAN_SHUTDOWN) {
    if (s->ssl_has_spill) ssl_discard_spill(s);
    s->ssl_deferred_close = 0;
    s->ssl_deferred_close_code = 0;
  }
  /* A second graceful close leaves the first one waiting for the peer. */
  if (code == LIBUS_SOCKET_CLOSE_CODE_CLEAN_SHUTDOWN && !reason &&
      !us_socket_is_closed(s) && s_ssl(s) && !s->ssl_fatal_error &&
      (SSL_get_shutdown(s_ssl(s)) & (SSL_SENT_SHUTDOWN | SSL_RECEIVED_SHUTDOWN)) == SSL_SENT_SHUTDOWN) {
    ssl_send_lingering_fin(s);
    return s;
  }
  int shutdown_done = (code == LIBUS_SOCKET_CLOSE_CODE_CLEAN_SHUTDOWN) ? ssl_handle_shutdown(s) : 1;
  if (s->ssl_deferred_close) {
    s->ssl_deferred_close_code = (unsigned char)code;
    return s;
  }
  if (code != LIBUS_SOCKET_CLOSE_CODE_CLEAN_SHUTDOWN || shutdown_done) {
    return us_internal_socket_close_raw(s, code, reason);
  }
  ssl_send_lingering_fin(s);
  return s;
}
#define ssl_close us_internal_ssl_close

static struct us_socket_t *ssl_dispatch_read(struct us_socket_t *s, char *buf, int len) {
  if (s->ssl_deferred_close && s->ssl_deferred_close_code == LIBUS_SOCKET_CLOSE_CODE_FAST_SHUTDOWN) return s;
  return us_dispatch_data(s, buf, len);
}

static void ssl_update_handshake(struct us_socket_t *s) {
    if (!s->ssl || s->ssl_detach_pending || s->ssl_fatal_error || s->ssl_handshake_state != HANDSHAKE_PENDING) return;

  /* SSL_read may have driven the handshake to completion before we got here
   * (TLS 1.3 server: client's Finished + close_notify in one segment lands as
   * ZERO_RETURN with init already finished). Report success based on what
   * BoringSSL actually negotiated, not on whether the peer happens to have
   * already closed — RECEIVED_SHUTDOWN after a completed handshake is a clean
   * close, not a handshake failure. */
  if (SSL_is_init_finished(s_ssl(s))) {
    ssl_trigger_handshake(s, 1);
    return;
  }

  if (us_socket_is_closed(s)) {
    ssl_trigger_handshake(s, 0);
    return;
  }
  if (s_ssl(s) && (SSL_get_shutdown(s_ssl(s)) & SSL_RECEIVED_SHUTDOWN)) {
    ssl_trigger_handshake_econnreset(s);
    return;
  }

  struct loop_ssl_data *loop_ssl_data = ssl_set_loop_data(s);
  int corking = (s->ssl_defer_handshake_write && !SSL_is_server(s_ssl(s)));
  if (corking) loop_ssl_data->cork_handshake_write = 1;
  s->ssl_io_depth++;
  int result = SSL_do_handshake(s_ssl(s));
  s->ssl_io_depth--;
  loop_ssl_data->cork_handshake_write = 0;
  if (s->ssl_detach_pending && s->ssl_io_depth == 0) {
    us_internal_ssl_detach(s);
    return;
  }
  if (s->ssl_close_pending && s->ssl_io_depth == 0) {
    ssl_finish_pending_close(s);
    return;
  }
  if (ssl_gone(s)) return;

  if (SSL_get_shutdown(s_ssl(s)) & SSL_RECEIVED_SHUTDOWN) {
    if (result <= 0) {
      unsigned long ssl_err = ssl_peek_protocol_error();
      if (ssl_err != 0 && ERR_GET_LIB(ssl_err) == ERR_LIB_SSL &&
          ERR_GET_REASON(ssl_err) != SSL_R_CERTIFICATE_VERIFY_FAILED &&
          ERR_GET_REASON(ssl_err) != SSL_R_SSL_HANDSHAKE_FAILURE) {
        ERR_clear_error();
        s->ssl_fatal_error = 1;
        ssl_dispatch_protocol_error(s, ssl_err);
        if (ssl_gone(s)) return;
        ssl_flush_write_bio(s);
        ssl_close(s, 0, NULL);
        return;
      }
      ssl_trigger_handshake_econnreset(s);
      if (ssl_gone(s)) return;
    }
    ssl_close(s, 0, NULL);
    return;
  }

  if (result <= 0) {
    int err = SSL_get_error(s_ssl(s), result);
    if (err == SSL_ERROR_PENDING_CERTIFICATE) {
      s->ssl_handshake_state = HANDSHAKE_PENDING;
      return;
    }
    if (err != SSL_ERROR_WANT_READ && err != SSL_ERROR_WANT_WRITE) {
      if (corking && s->ssl_has_spill) ssl_discard_spill(s);
      unsigned long ssl_err = ssl_peek_protocol_error();
      if (err == SSL_ERROR_SSL || err == SSL_ERROR_SYSCALL) {
        ERR_clear_error();
        s->ssl_fatal_error = 1;
      }
      if (ERR_GET_LIB(ssl_err) == ERR_LIB_SSL &&
          ERR_GET_REASON(ssl_err) == SSL_R_PEER_DID_NOT_RETURN_A_CERTIFICATE) {
        s->ssl_handshake_state = HANDSHAKE_COMPLETED;
        struct us_bun_verify_error_t verify_error = {
            .error = X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT,
            .code = "ERR_SSL_PEER_DID_NOT_RETURN_A_CERTIFICATE",
            .reason = "Peer did not return a certificate"};
        us_dispatch_handshake(s, 0, verify_error);
        return;
      }
      if (ssl_err != 0 && ERR_GET_LIB(ssl_err) == ERR_LIB_SSL) {
        X509 *peer_cert = SSL_get_peer_certificate(s_ssl(s));
        int has_cert_err = peer_cert != NULL && us_internal_ssl_verify_error(s).error != 0;
        if (peer_cert) X509_free(peer_cert);
        if (!has_cert_err) {
          ssl_dispatch_protocol_error(s, ssl_err);
          if (ssl_gone(s)) return;
          ssl_flush_write_bio(s);
          ssl_close(s, 0, NULL);
          return;
        }
      }
      if (err == SSL_ERROR_SYSCALL && ssl_err == 0) {
        ssl_trigger_handshake_econnreset(s);
        if (!ssl_gone(s)) {
          us_internal_socket_close_raw(s, LIBUS_ECONNRESET, NULL);
        }
        return;
      }
      ssl_trigger_handshake(s, 0);
      return;
    }
    if (corking && s->ssl_has_spill) ssl_flush_spill(s);
    s->ssl_handshake_state = HANDSHAKE_PENDING;
    s->ssl_write_wants_read = 1;
    return;
  }

  s->ssl_handshake_corked = (corking && s->ssl_has_spill) ? 1 : 0;
  ssl_trigger_handshake(s, 1);
  if (ssl_gone(s)) return;
  s->ssl_write_wants_read = 1;
}

/* ── Event hooks (called from loop.c / socket.c when s->ssl != NULL) ────── */

struct us_socket_t *us_internal_ssl_on_open(struct us_socket_t *s, int is_client,
                                            char *ip, int ip_length) {
  ssl_set_loop_data(s);
  s->ssl_in_open = 1;
  struct us_socket_t *result = us_dispatch_open(s, is_client, ip, ip_length);
  if (!result || ssl_gone(result)) return result;
  result->ssl_in_open = 0;
  /* Kick the handshake immediately — some peers stall waiting for ClientHello. */
  ssl_update_handshake(result);
  if (!ssl_gone(result) && result->ssl_shutdown_pending) {
    result->ssl_shutdown_pending = 0;
    us_internal_ssl_shutdown(result);
  }
  return result;
}

struct us_socket_t *us_internal_ssl_on_close(struct us_socket_t *s, int code, void *reason) {
  ssl_set_loop_data(s);
  struct us_socket_t *ret = us_dispatch_close(s, code, reason);
  /* Free SSL after on_close so user code can still inspect ALPN / cert. */
  us_internal_ssl_detach(s);
  return ret;
}

static int ssl_defer_end(struct us_socket_t *s) {
  if (s->ssl_deferred_end) return 1;
  struct loop_ssl_data *ld = (struct loop_ssl_data *)s->group->loop->data.ssl_data;
  if (!ld) return 0;
  if (ld->deferred_ends_len == ld->deferred_ends_cap) {
    size_t new_cap = ld->deferred_ends_cap ? ld->deferred_ends_cap * 2 : 8;
    struct us_socket_t **grown =
        us_realloc(ld->deferred_ends, new_cap * sizeof(struct us_socket_t *));
    if (!grown) return 0;
    ld->deferred_ends = grown;
    ld->deferred_ends_cap = new_cap;
  }
  ld->deferred_ends[ld->deferred_ends_len++] = s;
  s->ssl_deferred_end = 1;
  return 1;
}

int us_internal_ssl_has_deferred_end(struct us_loop_t *loop) {
  struct loop_ssl_data *ld = (struct loop_ssl_data *)loop->data.ssl_data;
  return ld && ld->deferred_ends_len > 0;
}

void us_internal_ssl_flush_deferred_ends(struct us_loop_t *loop) {
  struct loop_ssl_data *ld = (struct loop_ssl_data *)loop->data.ssl_data;
  if (!ld || ld->deferred_ends_len == 0) return;
  size_t count = ld->deferred_ends_len;
  for (size_t i = 0; i < count; i++) {
    struct us_socket_t *s = ld->deferred_ends[i];
    ld->deferred_ends[i] = NULL;
    if (!s || !s->ssl_deferred_end) continue;
    s->ssl_deferred_end = 0;
    if (ssl_gone(s)) continue;
    if (!(SSL_get_shutdown(s_ssl(s)) & SSL_SENT_SHUTDOWN) &&
        s->ssl_handshake_state == HANDSHAKE_COMPLETED) {
      us_dispatch_end(s);
    } else {
      ssl_close(s, 0, NULL);
    }
  }
  if (ld->deferred_ends_len == count) {
    ld->deferred_ends_len = 0;
  } else {
    size_t rem = ld->deferred_ends_len - count;
    memmove(ld->deferred_ends, ld->deferred_ends + count,
            rem * sizeof(struct us_socket_t *));
    ld->deferred_ends_len = rem;
  }
}

struct us_socket_t *us_internal_ssl_on_end(struct us_socket_t *s) {
  ssl_set_loop_data(s);
  s->ssl_received_eof = 1;
  if (!ssl_gone(s) && s->ssl_handshake_state == HANDSHAKE_COMPLETED) {
    int shutdown_flags = SSL_get_shutdown(s_ssl(s));
    if (!(shutdown_flags & SSL_SENT_SHUTDOWN)) {
      if (shutdown_flags & SSL_RECEIVED_SHUTDOWN) {
        return s;
      }
      return us_dispatch_end(s);
    }
    if (!(shutdown_flags & SSL_RECEIVED_SHUTDOWN)) {
      s = us_dispatch_end(s);
      if (!s || ssl_gone(s) || us_socket_is_closed(s)) return s;
    }
  }
  /* If a TLS Alert arrived right before TCP FIN while the handshake was still
   * in progress, drain any pending buffered data in BoringSSL/rbio so the
   * ERR_SSL_*_ALERT_* error is surfaced instead of a generic ECONNRESET. */
  if (!ssl_gone(s) && s->ssl_handshake_state != HANDSHAKE_COMPLETED && s_ssl(s)) {
    BIO *rbio = SSL_get_rbio(s_ssl(s));
    if ((rbio && BIO_pending(rbio) > 0) || SSL_pending(s_ssl(s)) > 0) {
      s->ssl_io_depth++;
      int result = SSL_do_handshake(s_ssl(s));
      s->ssl_io_depth--;
      if (s->ssl_detach_pending && s->ssl_io_depth == 0) {
        us_internal_ssl_detach(s);
        return NULL;
      }
      if (s->ssl_close_pending && s->ssl_io_depth == 0) {
        ssl_finish_pending_close(s);
        return NULL;
      }
      if (ssl_gone(s)) return NULL;
      if (result <= 0) {
        int err = SSL_get_error(s_ssl(s), result);
        if (err == SSL_ERROR_SSL || err == SSL_ERROR_SYSCALL) {
          unsigned long ssl_err = ssl_peek_protocol_error();
          ERR_clear_error();
          if (ssl_err != 0 && ERR_GET_LIB(ssl_err) == ERR_LIB_SSL &&
              us_internal_ssl_verify_error(s).error == 0) {
            s->ssl_fatal_error = 1;
            ssl_dispatch_protocol_error(s, ssl_err);
            if (ssl_gone(s)) return NULL;
          }
        }
      }
    }
  }
  /* TCP FIN under TLS — send our close_notify (if not already) and raw-close. */
  return ssl_close(s, 0, NULL);
}

struct us_socket_t *us_internal_ssl_on_timeout(struct us_socket_t *s) {
  /* close_notify was sent and we deferred the raw close waiting for the peer's reply; on timeout, close now. */
  if (s->ssl && (SSL_get_shutdown(s_ssl(s)) & SSL_SENT_SHUTDOWN)) {
    return us_internal_socket_close_raw(s, LIBUS_SOCKET_CLOSE_CODE_CLEAN_SHUTDOWN, NULL);
  }
  return us_dispatch_timeout(s);
}

struct us_socket_t *us_internal_ssl_on_writable(struct us_socket_t *s) {
  ssl_set_loop_data(s);
  s->ssl_handshake_corked = 0;
  if (s->ssl_has_spill) {
    int spill_status = ssl_flush_spill_status(s);
    if (spill_status == 0) {
      return s;
    }
    if (spill_status < 0) {
      ssl_discard_spill(s);
      return us_internal_socket_close_raw(s, LIBUS_SOCKET_CLOSE_CODE_CONNECTION_RESET, NULL);
    }
  }
  if (s->ssl_deferred_close) {
    int deferred_code = s->ssl_deferred_close_code;
    s->ssl_deferred_close = 0;
    s->ssl_deferred_close_code = 0;
    if (us_internal_ssl_close(s, deferred_code, NULL) != s || ssl_gone(s)) return s;
    return s;
  }
  if (s->ssl_shutdown_pending) {
    s->ssl_shutdown_pending = 0;
    us_internal_ssl_shutdown(s);
    return s;
  }
  ssl_update_handshake(s);
  if (ssl_gone(s)) return s;

  if (s->ssl_read_wants_write) {
    s->ssl_read_wants_write = 0;
    /* Re-enter the data path with an empty buffer; SSL_read will pull from
     * the kernel via the next readable event but this lets it flush any
     * pending decrypt that was blocked on a write. */
    s = us_internal_ssl_on_data(s, "", 0);
    if (!s || ssl_gone(s)) return s;
  }
  if (us_internal_ssl_is_shut_down(s)) return s;

  if (s->ssl_handshake_state != HANDSHAKE_PENDING) {
    s = us_dispatch_writable(s);
  }
  return s;
}

struct us_socket_t *us_internal_ssl_on_data(struct us_socket_t *s, char *data, int length) {
  /* upgradeTLS [raw, _] half observes ciphertext before SSL_read consumes it.
   * Skip the empty-flush call from on_writable (length==0 → no real wire bytes). */
  if (s->ssl_raw_tap && length > 0) {
    s = us_dispatch_ssl_raw_tap(s, data, length);
    if (!s || us_socket_is_closed(s) || !s->ssl) return s;
  }

  struct loop_ssl_data *loop_ssl_data = ssl_set_loop_data(s);

  loop_ssl_data->ssl_read_input = data;
  loop_ssl_data->ssl_read_input_length = length;

  if (us_socket_is_closed(s)) return NULL;
  if (!s->ssl || !s_ssl(s) || s->ssl_fatal_error || s->ssl_detach_pending) {
    ssl_close(s, 0, NULL);
    return NULL;
  }

  /* DO NOT call ssl_update_handshake() before the SSL_read loop. SSL_read
   * drives the handshake itself; firing on_handshake here lets the JS callback
   * write() → ssl_set_loop_data() → clobber the BIO buffer that still holds
   * piggybacked application data. The on_writable tail-call below (gated on
   * ssl_write_wants_read, which on_open()'s update_handshake set) is what
   * pulls the server's handshake event through after each round-trip. */

  int read = 0;
restart:
  while (1) {
    int corking = (s->ssl_handshake_state == HANDSHAKE_PENDING && s->ssl_defer_handshake_write && !SSL_is_server(s_ssl(s)));
    if (corking) loop_ssl_data->cork_handshake_write = 1;
    s->ssl_io_depth++;
    int just_read = SSL_read(s_ssl(s),
                             loop_ssl_data->ssl_read_output + LIBUS_RECV_BUFFER_PADDING + read,
                             LIBUS_RECV_BUFFER_LENGTH - read);
    s->ssl_io_depth--;
    loop_ssl_data->cork_handshake_write = 0;
    if (s->ssl_detach_pending && s->ssl_io_depth == 0) {
      us_internal_ssl_detach(s);
      return NULL;
    }
    if (s->ssl_close_pending && s->ssl_io_depth == 0) {
      ssl_finish_pending_close(s);
      return NULL;
    }
    if (ssl_gone(s)) return NULL;

    if (just_read <= 0) {
      int err = SSL_get_error(s_ssl(s), just_read);
      if (err != SSL_ERROR_WANT_READ && err != SSL_ERROR_WANT_WRITE &&
          err != SSL_ERROR_PENDING_CERTIFICATE) {
        if (err == SSL_ERROR_WANT_RENEGOTIATE) {
          if (s->ssl_handshake_state == HANDSHAKE_PENDING) {
            ssl_trigger_handshake(s, 1);
            if (ssl_gone(s)) return NULL;
            loop_ssl_data->ssl_socket = s;
          }
          if (ssl_renegotiate(s)) continue;
          if (ssl_gone(s)) return NULL;
          int already_sent_shutdown = (SSL_get_shutdown(s_ssl(s)) & SSL_SENT_SHUTDOWN) != 0;
          if (read) {
            s = ssl_dispatch_read(s, loop_ssl_data->ssl_read_output + LIBUS_RECV_BUFFER_PADDING, read);
            read = 0;
            if (!s || ssl_gone(s)) return NULL;
          }
          if (already_sent_shutdown) {
            s->ssl_fatal_error = 1;
            ssl_close(s, 0, NULL);
            return NULL;
          }
          s->ssl_fatal_error = 1;
          us_dispatch_ssl_error(s, "EPROTO", "error:100000b6:SSL routines:OPENSSL_internal:NO_RENEGOTIATION");
          if (ssl_gone(s)) return NULL;
          ssl_close(s, 0, NULL);
          return NULL;
        } else if (err == SSL_ERROR_ZERO_RETURN) {
          /* Remote close_notify. Flush what we decrypted. */
          if (s->ssl_handshake_state != HANDSHAKE_COMPLETED && SSL_is_init_finished(s_ssl(s))) {
            s->ssl_handshake_corked = (corking && s->ssl_has_spill) ? 1 : 0;
            ssl_trigger_handshake(s, 1);
            if (ssl_gone(s)) return NULL;
          } else if (s->ssl_handshake_state != HANDSHAKE_COMPLETED) {
            if (corking && s->ssl_has_spill) ssl_discard_spill(s);
            s->ssl_fatal_error = 1;
            ssl_trigger_handshake_econnreset(s);
            if (ssl_gone(s)) return NULL;
            ssl_close(s, 0, NULL);
            return NULL;
          } else if (corking && s->ssl_has_spill) {
            ssl_discard_spill(s);
          }
          if (read) {
            s = ssl_dispatch_read(s, loop_ssl_data->ssl_read_output + LIBUS_RECV_BUFFER_PADDING, read);
            if (!s || ssl_gone(s)) return NULL;
          }
          if (s->ssl_deferred_close) return s;
          if (!(SSL_get_shutdown(s_ssl(s)) & SSL_SENT_SHUTDOWN) && s->ssl_handshake_state == HANDSHAKE_COMPLETED) {
            if (read && ssl_defer_end(s)) return s;
            return us_dispatch_end(s);
          }
          ssl_close(s, 0, NULL);
          return NULL;
        }

        if (err == SSL_ERROR_SSL || err == SSL_ERROR_SYSCALL) {
          if (corking && s->ssl_has_spill) ssl_discard_spill(s);
          if (s->ssl_handshake_state != HANDSHAKE_COMPLETED && SSL_is_init_finished(s_ssl(s))) {
            s->ssl_handshake_corked = 0;
            ssl_trigger_handshake(s, 1);
            if (ssl_gone(s)) return NULL;
            loop_ssl_data->ssl_socket = s;
          }
          unsigned long ssl_err = ssl_peek_protocol_error();
          ERR_clear_error();
          int has_peer_cert = 0;
          if (s->ssl_handshake_state != HANDSHAKE_COMPLETED) {
            X509 *peer_cert = SSL_get_peer_certificate(s_ssl(s));
            if (peer_cert) {
              has_peer_cert = 1;
              X509_free(peer_cert);
            }
          }
          if (s->ssl_handshake_state != HANDSHAKE_COMPLETED &&
              ERR_GET_LIB(ssl_err) == ERR_LIB_SSL &&
              ERR_GET_REASON(ssl_err) == SSL_R_TLSV1_ALERT_CERTIFICATE_REQUIRED) {
            s->ssl_handshake_state = HANDSHAKE_COMPLETED;
            struct us_bun_verify_error_t verify_error = {
                .error = X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT,
                .code = "ERR_SSL_TLSV1_ALERT_CERTIFICATE_REQUIRED",
                .reason = "tlsv1 alert certificate required"};
            us_dispatch_handshake(s, 0, verify_error);
            if (ssl_gone(s)) return NULL;
          } else if (ssl_err != 0 && ERR_GET_LIB(ssl_err) == ERR_LIB_SSL &&
                     (ERR_GET_REASON(ssl_err) == SSL_R_HTTP_REQUEST ||
                      ERR_GET_REASON(ssl_err) == SSL_R_WRONG_VERSION_NUMBER)) {
            if (read) {
              s = ssl_dispatch_read(s, loop_ssl_data->ssl_read_output + LIBUS_RECV_BUFFER_PADDING, read);
              read = 0;
              if (!s || ssl_gone(s)) return NULL;
            }
            s->ssl_fatal_error = 1;
            ssl_dispatch_protocol_error(s, ssl_err);
            if (ssl_gone(s)) return NULL;
          } else if (s->ssl_handshake_state != HANDSHAKE_COMPLETED &&
                     (SSL_get_shutdown(s_ssl(s)) & SSL_RECEIVED_SHUTDOWN) &&
                     (ssl_err == 0 || ERR_GET_REASON(ssl_err) == SSL_R_SSL_HANDSHAKE_FAILURE)) {
            s->ssl_fatal_error = 1;
            ssl_trigger_handshake_econnreset(s);
            if (ssl_gone(s)) return NULL;
          } else if (ssl_err != 0 && ERR_GET_LIB(ssl_err) == ERR_LIB_SSL &&
                     ERR_GET_REASON(ssl_err) != SSL_R_CERTIFICATE_VERIFY_FAILED) {
            if (read) {
              s = ssl_dispatch_read(s, loop_ssl_data->ssl_read_output + LIBUS_RECV_BUFFER_PADDING, read);
              read = 0;
              if (!s || ssl_gone(s)) return NULL;
            }
            s->ssl_fatal_error = 1;
            ssl_dispatch_protocol_error(s, ssl_err);
            if (ssl_gone(s)) return NULL;
          } else if (s->ssl_handshake_state != HANDSHAKE_COMPLETED &&
                     has_peer_cert &&
                     us_internal_ssl_verify_error(s).error != 0) {
            ssl_trigger_handshake(s, SSL_is_init_finished(s_ssl(s)) ? 1 : 0);
            if (ssl_gone(s)) return NULL;
          }
          s->ssl_fatal_error = 1;
        }
        ssl_flush_write_bio(s);
        ssl_close(s, 0, NULL);
        return NULL;
      } else {
        if (err == SSL_ERROR_WANT_WRITE) s->ssl_read_wants_write = 1;

        /* A suspended handshake reads nothing, so buffer its input until the SNICallback answers.
         * Otherwise unread ciphertext means the TLS framing is broken, so close. */
        if (loop_ssl_data->ssl_read_input_length &&
            (err != SSL_ERROR_PENDING_CERTIFICATE || !ssl_hold_input(s, loop_ssl_data))) {
          return ssl_close(s, 0, NULL);
        }
        if (err == SSL_ERROR_PENDING_CERTIFICATE) break;
        /* SSL_read drove the handshake to completion but returned no app
         * data (peer's Finished arrived alone). Fire on_handshake here —
         * deferring to the on_writable tail-call lets the low-prio queue
         * (SSL_in_init throttles to 5/tick) reorder the server's
         * secureConnection event past the client's close under fan-out
         * loads. The save/restore below makes this safe even if the JS
         * callback writes; with read==0 the buffer is empty anyway. */
        if (s->ssl_handshake_state != HANDSHAKE_COMPLETED && SSL_is_init_finished(s_ssl(s))) {
          s->ssl_handshake_corked = (corking && s->ssl_has_spill) ? 1 : 0;
          ssl_trigger_handshake(s, 1);
          if (ssl_gone(s)) return NULL;
          loop_ssl_data->ssl_socket = s;
        } else if (corking && s->ssl_has_spill) {
          ssl_flush_spill(s);
        }
        if (!read) break;

        s = ssl_dispatch_read(s, loop_ssl_data->ssl_read_output + LIBUS_RECV_BUFFER_PADDING, read);
        if (!s || ssl_gone(s)) return NULL;
        break;
      }
    } else if (s->ssl_handshake_state != HANDSHAKE_COMPLETED) {
      /* SSL_read returned application data with the handshake having
       * finished inside it. Fire on_handshake before delivering data so the
       * caller can inspect ALPN and re-tag the socket. The save/restore lets
       * the JS callback write() without clobbering the BIO buffer that may
       * still hold ciphertext for the next SSL_read. (PR #25946 gated this to
       * clients because the server-side fire reordered node:http2/grpc-js
       * session setup; the save/restore here is what was missing — those
       * suites are re-verified below.) */
      char *saved_input = loop_ssl_data->ssl_read_input;
      unsigned int saved_length = loop_ssl_data->ssl_read_input_length;
      unsigned int saved_offset = loop_ssl_data->ssl_read_input_offset;
      s->ssl_handshake_corked = (corking && s->ssl_has_spill) ? 1 : 0;
      ssl_trigger_handshake(s, 1);
      if (ssl_gone(s)) return NULL;
      loop_ssl_data->ssl_read_input = saved_input;
      loop_ssl_data->ssl_read_input_length = saved_length;
      loop_ssl_data->ssl_read_input_offset = saved_offset;
      loop_ssl_data->ssl_socket = s;
    }

    read += just_read;

    if (read == LIBUS_RECV_BUFFER_LENGTH) {
      char *saved_input = loop_ssl_data->ssl_read_input;
      unsigned int saved_length = loop_ssl_data->ssl_read_input_length;
      unsigned int saved_offset = loop_ssl_data->ssl_read_input_offset;
      s = ssl_dispatch_read(s, loop_ssl_data->ssl_read_output + LIBUS_RECV_BUFFER_PADDING, read);
      if (!s || ssl_gone(s)) return NULL;
      loop_ssl_data->ssl_read_input = saved_input;
      loop_ssl_data->ssl_read_input_length = saved_length;
      loop_ssl_data->ssl_read_input_offset = saved_offset;
      loop_ssl_data->ssl_socket = s;
      read = 0;
      goto restart;
    }
  }

  /* If the last SSL_write failed with WANT_READ and we've now read, give the
   * application a writable callback — but not if SSL_read just told us it
   * needs to write first (would recurse). Re-check s->ssl: any dispatch above may
   * have closed and freed s->ssl. */
  if (ssl_gone(s)) return NULL;
  if (s->ssl_write_wants_read && !s->ssl_read_wants_write) {
    s->ssl_write_wants_read = 0;
    s = us_internal_ssl_on_writable(s);
    if (!s || ssl_gone(s)) return NULL;
  }

  return s;
}

/* Throttle reading for sockets still in TLS init — the kernel buffers for us
 * and the expensive crypto work is the first step, so deprioritising
 * mid-handshake sockets keeps fully-established ones responsive under load. */
int us_internal_ssl_is_low_prio(struct us_socket_t *s) {
  return SSL_in_init(s_ssl(s));
}

/* ── Socket-level accessors / write / shutdown ───────────────────────────── */

int us_internal_ssl_is_shut_down(struct us_socket_t *s) {
    /* Check the TCP poll-type directly; us_socket_is_shut_down() is TCP-level
   * and does not re-dispatch to SSL. */
  if (us_internal_poll_type(&s->p) == POLL_TYPE_SOCKET_SHUT_DOWN) return 1;
  return !s->ssl || !s_ssl(s) || (SSL_get_shutdown(s_ssl(s)) & SSL_SENT_SHUTDOWN) || s->ssl_fatal_error;
}

int us_internal_ssl_is_handshake_finished(struct us_socket_t *s) {
  if (!s->ssl || !s_ssl(s)) return 0;
  return SSL_is_init_finished(s_ssl(s));
}

int us_internal_ssl_handshake_callback_has_fired(struct us_socket_t *s) {
  return s->ssl && s->ssl_handshake_state == HANDSHAKE_COMPLETED;
}

void *us_internal_ssl_get_native_handle(struct us_socket_t *s) {
  return s->ssl ? s_ssl(s) : NULL;
}

int us_internal_ssl_write(struct us_socket_t *s, const char *data, int length) {
  if (us_socket_is_closed(s) || us_internal_ssl_is_shut_down(s) || length == 0) return 0;

  /* Called from inside SSL_read/SSL_do_handshake on this socket (an ALPN/SNI
   * callback writing): wait for the handshake, same as WANT_READ below. */
  if (s->ssl_io_depth > 0) {
    s->ssl_write_wants_read = 1;
    return 0;
  }

  struct loop_ssl_data *loop_ssl_data = (struct loop_ssl_data *)s->group->loop->data.ssl_data;
  char *saved_input = loop_ssl_data->ssl_read_input;
  unsigned int saved_length = loop_ssl_data->ssl_read_input_length;
  unsigned int saved_offset = loop_ssl_data->ssl_read_input_offset;
  struct us_socket_t *saved_socket = loop_ssl_data->ssl_socket;

  loop_ssl_data->ssl_read_input_length = 0;
  loop_ssl_data->ssl_read_input_offset = 0;
  loop_ssl_data->ssl_socket = s;

  s->ssl_handshake_corked = 0;
  if (s->ssl_has_spill && !ssl_flush_spill(s)) {
    loop_ssl_data->ssl_read_input = saved_input;
    loop_ssl_data->ssl_read_input_length = saved_length;
    loop_ssl_data->ssl_read_input_offset = saved_offset;
    loop_ssl_data->ssl_socket = saved_socket;
    return 0;
  }

  int total = 0;
  int written = 1;
  while (total < length) {
    int remaining = length - total;
    int chunk = remaining > 16384 ? 16384 : remaining;
    written = SSL_write(s_ssl(s), data + total, chunk);
    if (written <= 0) break;
    total += written;
    if (s->ssl_has_spill) break;
  }
  if (written <= 0) {
    int err = SSL_get_error(s_ssl(s), written);
    if (err == SSL_ERROR_WANT_READ) {
      s->ssl_write_wants_read = 1;
    } else if (err == SSL_ERROR_SSL || err == SSL_ERROR_SYSCALL) {
      unsigned long ssl_err = ssl_peek_protocol_error();
      ERR_clear_error();
      if (err == SSL_ERROR_SYSCALL && ssl_err == 0 && s->ssl_handshake_state == HANDSHAKE_COMPLETED) {
        /* Peer may have reset the upload after sending a response (e.g. 413);
         * stop further writes without killing the read path before on_data
         * drains what already arrived. */
        SSL_set_shutdown(s_ssl(s), SSL_get_shutdown(s_ssl(s)) | SSL_SENT_SHUTDOWN);
      } else {
        s->ssl_fatal_error = 1;
        if (err == SSL_ERROR_SYSCALL && ssl_err == 0 && s->ssl_handshake_state == HANDSHAKE_PENDING) {
          ssl_trigger_handshake_econnreset(s);
          if (!ssl_gone(s)) {
            us_internal_socket_close_raw(s, LIBUS_ECONNRESET, NULL);
          }
        }
      }
    }
  }
  loop_ssl_data->ssl_read_input = saved_input;
  loop_ssl_data->ssl_read_input_length = saved_length;
  loop_ssl_data->ssl_read_input_offset = saved_offset;
  loop_ssl_data->ssl_socket = saved_socket;
  return total;
}

void us_internal_ssl_shutdown(struct us_socket_t *s) {
  if (us_socket_is_closed(s) || us_internal_ssl_is_shut_down(s)) return;

  struct loop_ssl_data *loop_ssl_data = (struct loop_ssl_data *)s->group->loop->data.ssl_data;
  char *saved_input = loop_ssl_data->ssl_read_input;
  unsigned int saved_length = loop_ssl_data->ssl_read_input_length;
  unsigned int saved_offset = loop_ssl_data->ssl_read_input_offset;
  struct us_socket_t *saved_socket = loop_ssl_data->ssl_socket;
  loop_ssl_data->ssl_read_input_length = 0;
  loop_ssl_data->ssl_read_input_offset = 0;
  loop_ssl_data->ssl_socket = s;

  ssl_flush_spill(s);
  if (s->ssl_has_spill || s->ssl_in_open) {
    s->ssl_shutdown_pending = 1;
    goto restore;
  }
  if (SSL_in_init(s_ssl(s))) {
    us_internal_socket_raw_shutdown(s);
    goto restore;
  }
  int ret = SSL_shutdown(s_ssl(s));

  if (SSL_get_quiet_shutdown(s_ssl(s))) {
    us_internal_socket_raw_shutdown(s);
    goto restore;
  }
  if (ret < 0) {
    int err = SSL_get_error(s_ssl(s), ret);
    if (err == SSL_ERROR_SSL || err == SSL_ERROR_SYSCALL) {
      ERR_clear_error();
      s->ssl_fatal_error = 1;
    }
  }
  if (s->ssl_has_spill || s->ssl_in_open) {
    s->ssl_shutdown_pending = 1;
    goto restore;
  }
  if (ret == 1 || (SSL_get_shutdown(s_ssl(s)) & SSL_RECEIVED_SHUTDOWN) || s->ssl_fatal_error) {
    us_internal_socket_raw_shutdown(s);
  }

restore:
  loop_ssl_data->ssl_read_input = saved_input;
  loop_ssl_data->ssl_read_input_length = saved_length;
  loop_ssl_data->ssl_read_input_offset = saved_offset;
  loop_ssl_data->ssl_socket = saved_socket;
}

void us_internal_ssl_handshake_abort(struct us_socket_t *s) {
  s->ssl_fatal_error = 1;
  ssl_close(s, 0, NULL);
}

/* ── Adopt-TLS (STARTTLS / Bun.connect upgrade) ──────────────────────────── */

struct us_socket_t *us_socket_adopt_tls_role(struct us_socket_t *s,
                                             struct us_socket_group_t *group,
                                             unsigned char kind, struct ssl_ctx_st *ssl_ctx,
                                             const char *sni, int is_client,
                                             int old_ext_size, int ext_size) {
  if (us_socket_is_closed(s)) return NULL;

  struct us_socket_t *new_s = us_socket_adopt(s, group, kind, old_ext_size, ext_size);
  if (!new_s) return NULL;

  us_internal_ssl_attach(new_s, ssl_ctx, is_client, sni, NULL);
  us_socket_resume(new_s);
  /* Do NOT kick the handshake or dispatch on_open here — the caller hasn't
   * repointed the ext slot yet, so any dispatch (open/handshake/close) would
   * land in the old (TCP) owner. Caller stashes ext, sets kind, fires its own
   * onOpen, then calls us_socket_start_tls_handshake() to send ClientHello. */
  return new_s;
}

struct us_socket_t *us_socket_adopt_tls(struct us_socket_t *s,
                                        struct us_socket_group_t *group,
                                        unsigned char kind, struct ssl_ctx_st *ssl_ctx,
                                        const char *sni, int old_ext_size,
                                        int ext_size) {
  return us_socket_adopt_tls_role(s, group, kind, ssl_ctx, sni, /*is_client*/1, old_ext_size, ext_size);
}

void us_socket_start_tls_handshake(struct us_socket_t *s) {
  if (!s->ssl || us_socket_is_closed(s)) return;
  ssl_set_loop_data(s);
  ssl_update_handshake(s);
}

void us_socket_feed_tls_initial_data(struct us_socket_t *s, const char *data, int length) {
  if (!s->ssl || us_socket_is_closed(s) || length <= 0) return;
  us_internal_ssl_on_data(s, (char *)data, length);
}

/* ── SNI on listen sockets ───────────────────────────────────────────────── */

static void sni_node_destructor(void *user) {
  struct sni_node_t *node = (struct sni_node_t *)user;
  if (!node) return;
  SSL_CTX_free(node->ctx);
  us_free(node);
}

static struct us_sni_tree_t *us_sni_tree_new(void) {
  struct us_sni_tree_t *sni = us_malloc(sizeof(struct us_sni_tree_t));
  sni->tree = sni_new();
  sni->refs = 1;
  sni->on_server_name = NULL;
  return sni;
}

enum {
  SNI_STATE_NONE = 0,
  SNI_STATE_PENDING = 1,
  SNI_STATE_DONE = 2,
  SNI_STATE_ERROR = 3,
};

static void apply_sni_ctx(SSL *ssl, SSL_CTX *ctx) {
  if (SSL_get_SSL_CTX(ssl) == ctx) {
    X509 *x509 = SSL_CTX_get0_certificate(ctx);
    EVP_PKEY *pkey = SSL_CTX_get0_privatekey(ctx);
    if (x509 && pkey) {
      SSL_use_certificate(ssl, x509);
      SSL_use_PrivateKey(ssl, pkey);
      STACK_OF(X509) *chain = NULL;
      if (SSL_CTX_get0_chain_certs(ctx, &chain) == 1 && chain) {
        SSL_set1_chain(ssl, chain);
      } else {
        SSL_clear_chain_certs(ssl);
      }
    }
  } else {
    SSL_set_SSL_CTX(ssl, ctx);
  }
  SSL_set0_verify_cert_store(ssl, NULL);
  SSL_set_verify(ssl, SSL_CTX_get_verify_mode(ctx),
                 SSL_CTX_get_verify_callback(ctx));
  STACK_OF(X509_NAME) *ca_list = SSL_CTX_get_client_CA_list(ctx);
  if (ca_list) {
    SSL_set_client_CA_list(ssl, SSL_dup_CA_list(ca_list));
  }
}

static enum ssl_select_cert_result_t select_cert_cb(const SSL_CLIENT_HELLO *client_hello) {
  SSL *ssl = client_hello ? client_hello->ssl : NULL;
  if (!ssl) return ssl_select_cert_success;

  struct us_socket_t *s = (us_ssl_socket_ex_idx >= 0)
      ? (struct us_socket_t *)SSL_get_ex_data(ssl, us_ssl_socket_ex_idx)
      : NULL;
  if (!s) return ssl_select_cert_success;

  if (s->ssl_sni_state == SNI_STATE_DONE) return ssl_select_cert_success;
  if (s->ssl_sni_state == SNI_STATE_ERROR) return ssl_select_cert_retry;
  if (s->ssl_sni_state == SNI_STATE_PENDING) return ssl_select_cert_retry;

  struct us_sni_tree_t *sni = (us_ssl_sni_ex_idx >= 0)
      ? (struct us_sni_tree_t *)SSL_get_ex_data(ssl, us_ssl_sni_ex_idx)
      : NULL;
  if (!sni || !sni->on_server_name) {
    s->ssl_sni_state = SNI_STATE_DONE;
    return ssl_select_cert_success;
  }

  const char *hostname = SSL_get_servername(ssl, TLSEXT_NAMETYPE_host_name);
  if (!hostname || !hostname[0]) {
    s->ssl_sni_state = SNI_STATE_DONE;
    return ssl_select_cert_success;
  }

  char host_buf[256];
  size_t host_len = strlen(hostname);
  const char *safe_hostname = hostname;
  if (host_len < sizeof(host_buf)) {
    memcpy(host_buf, hostname, host_len + 1);
    safe_hostname = host_buf;
  }

  s->ssl_sni_state = SNI_STATE_PENDING;
  sni->on_server_name(s, safe_hostname);

  if (ssl_gone(s)) return ssl_select_cert_error;
  if (s->ssl_sni_state == SNI_STATE_ERROR) return ssl_select_cert_retry;
  if (s->ssl_sni_state == SNI_STATE_DONE) return ssl_select_cert_success;
  return ssl_select_cert_retry;
}

void us_internal_ssl_sni_resolve(struct us_socket_t *s, SSL_CTX *ctx, int failed) {
  if (!s || !s->ssl || us_socket_is_closed(s) || s->ssl_detach_pending) return;
  if (failed) {
    s->ssl_sni_state = SNI_STATE_ERROR;
    if (s->ssl_io_depth > 0) {
      s->ssl_close_pending = 1;
    } else {
      ssl_set_loop_data(s);
      ssl_finish_pending_close(s);
    }
    return;
  }
  s->ssl_sni_state = SNI_STATE_DONE;
  if (ctx) {
    apply_sni_ctx(s_ssl(s), ctx);
    s->ssl_sni_selected = 1;
  }
  if (s->ssl_io_depth == 0) {
    struct loop_ssl_data *loop_ssl_data = ssl_set_loop_data(s);
    /* Take held early data before re-driving the handshake, which can free the SSL. */
    struct us_ssl_held_t *held = NULL;
    if (us_ssl_sni_held_ex_idx >= 0) {
      held = (struct us_ssl_held_t *)SSL_get_ex_data(s_ssl(s), us_ssl_sni_held_ex_idx);
      if (held) SSL_set_ex_data(s_ssl(s), us_ssl_sni_held_ex_idx, NULL);
    }
    ssl_update_handshake(s);
    if (held) {
      if (!ssl_gone(s) && s->ssl_handshake_state == HANDSHAKE_PENDING) {
        unsigned char raw_tap = s->ssl_raw_tap;
        s->ssl_raw_tap = 0;
        struct us_socket_t *fed = us_internal_ssl_on_data(s, held->data, (int)held->length);
        if (fed && !ssl_gone(fed)) fed->ssl_raw_tap = raw_tap;
        loop_ssl_data->ssl_read_input_length = 0;
      }
      us_free(held);
    }
  }
}

void us_internal_ssl_mark_sni_selected(struct us_socket_t *s) {
  if (s) s->ssl_sni_selected = 1;
}

X509 *us_ssl_get_certificate(SSL *ssl) {
  if (!ssl) return NULL;
  X509 *cert = SSL_get_certificate(ssl);
  if (cert) return cert;
  us_ex_idx_ensure();
  if (us_ssl_selected_cert_ex_idx >= 0) {
    X509 *persisted = (X509 *)SSL_get_ex_data(ssl, us_ssl_selected_cert_ex_idx);
    if (persisted) return persisted;
  }
  if (us_cred_x509_ex_idx < 0) return NULL;
  const SSL_CREDENTIAL *cred = SSL_get0_selected_credential(ssl);
  if (!cred) return NULL;
  return (X509 *)SSL_CREDENTIAL_get_ex_data(cred, us_cred_x509_ex_idx);
}

static int sni_cb(SSL *ssl, int *al, void *arg) {
  (void)arg;
  if (!ssl) return SSL_TLSEXT_ERR_NOACK;
  struct us_socket_t *s = (us_ssl_socket_ex_idx >= 0)
      ? (struct us_socket_t *)SSL_get_ex_data(ssl, us_ssl_socket_ex_idx)
      : NULL;
  if (s && s->ssl_sni_selected) return SSL_TLSEXT_ERR_OK;
  const char *hostname = SSL_get_servername(ssl, TLSEXT_NAMETYPE_host_name);
  if (hostname && hostname[0]) {
    struct sni_node_t *node = NULL;
    struct us_sni_tree_t *sni = NULL;
    if (us_ssl_sni_ex_idx >= 0) {
      sni = (struct us_sni_tree_t *)SSL_get_ex_data(ssl, us_ssl_sni_ex_idx);
      if (sni) {
        node = (struct sni_node_t *)sni_find(sni->tree, hostname);
      }
    }
    if (s && (us_socket_is_closed(s) || s->ssl_detach_pending)) {
      *al = SSL_AD_INTERNAL_ERROR;
      return SSL_TLSEXT_ERR_ALERT_FATAL;
    }
    if (node) {
      if (sni && sni->on_server_name) {
        SSL_CTX_set_select_certificate_cb(node->ctx, select_cert_cb);
      }
      apply_sni_ctx(ssl, node->ctx);
    }
  }
  return SSL_TLSEXT_ERR_OK;
}

int us_listen_socket_add_server_name(struct us_listen_socket_t *ls,
                                     const char *hostname_pattern,
                                     SSL_CTX *ctx, void *user) {
  SSL_CTX *default_ctx = ls->ssl_ctx;
  if (!default_ctx) return -1;

  if (!ls->sni) {
    ls->sni = us_sni_tree_new();
    /* Idempotent across listeners sharing this SSL_CTX — the callback reads
     * the listener off the SSL, not the arg. */
    SSL_CTX_set_tlsext_servername_callback(default_ctx, sni_cb);
  }

  struct sni_node_t *node = us_malloc(sizeof(struct sni_node_t));
  node->ctx = ctx;
  node->user = user;
  SSL_CTX_up_ref(ctx);
  /* Stash userdata on the SSL_CTX too so per-socket lookup via
   * SSL_get_SSL_CTX works regardless of which ctx the SNI cb selected. */
  us_ex_idx_ensure();
  SSL_CTX_set_ex_data(ctx, us_sni_ex_idx, user);

  struct sni_node_t *old = (struct sni_node_t *)sni_remove(ls->sni->tree, hostname_pattern);
  if (old) sni_node_destructor(old);

  if (sni_add(ls->sni->tree, hostname_pattern, node)) {
    /* Duplicate hostname — propagate so App.h's `if (result != 0)` rollback
     * (which frees the per-domain HttpRouter it just built) actually fires. */
    sni_node_destructor(node);
    return 1;
  }
  return 0;
}

void us_listen_socket_remove_server_name(struct us_listen_socket_t *ls,
                                         const char *hostname_pattern) {
  if (!ls->sni) return;
  struct sni_node_t *node = (struct sni_node_t *)sni_remove(ls->sni->tree, hostname_pattern);
  sni_node_destructor(node);
}

void *us_listen_socket_find_server_name_userdata(struct us_listen_socket_t *ls,
                                                 const char *hostname_pattern) {
  if (!ls->sni) return NULL;
  struct sni_node_t *node = (struct sni_node_t *)sni_find(ls->sni->tree, hostname_pattern);
  return node ? node->user : NULL;
}

void us_listen_socket_on_server_name(struct us_listen_socket_t *ls,
                                     void (*cb)(struct us_socket_t *, const char *)) {
  ls->on_server_name = cb;
  if (ls->ssl_ctx && !ls->sni) {
    ls->sni = us_sni_tree_new();
    SSL_CTX_set_tlsext_servername_callback(ls->ssl_ctx, sni_cb);
  }
  if (ls->sni) {
    ls->sni->on_server_name = cb;
  }
  if (ls->ssl_ctx) {
    SSL_CTX_set_select_certificate_cb(ls->ssl_ctx, select_cert_cb);
  }
}

X509_STORE *us_ssl_ctx_ensure_private_cert_store(SSL_CTX *ctx) {
  if (!ctx) return NULL;
  X509_STORE *store = SSL_CTX_get_cert_store(ctx);
  if (!store || store == us_get_shared_default_ca_store()) {
    store = us_get_default_ca_store();
    if (store) SSL_CTX_set_cert_store(ctx, store);
  }
  return store;
}

void *us_socket_server_name_userdata(struct us_socket_t *s) {
  if (!s->ssl || !s_ssl(s) || us_sni_ex_idx < 0) return NULL;
  return SSL_CTX_get_ex_data(SSL_get_SSL_CTX(s_ssl(s)), us_sni_ex_idx);
}

void *us_internal_ssl_sni_userdata(struct us_socket_t *s) {
  return us_socket_server_name_userdata(s);
}

void us_listen_socket_set_alpn(struct us_listen_socket_t *ls,
                               const unsigned char *protocols, unsigned int length, int required) {
  if (ls->alpn) {
    us_free(ls->alpn);
    ls->alpn = NULL;
    ls->alpn_length = 0;
  }
  if (protocols && length > 0) {
    unsigned char *copy = (unsigned char *)us_malloc(length);
    if (copy) {
      memcpy(copy, protocols, length);
      ls->alpn = copy;
      ls->alpn_length = length;
      ls->alpn_required = required;
    }
  } else {
    ls->alpn_required = 0;
  }
}

int us_socket_alpn_is_h2(struct us_socket_t *s) {
  if (!s->ssl) return 0;
  const unsigned char *proto = NULL;
  unsigned int len = 0;
  SSL_get0_alpn_selected(s_ssl(s), &proto, &len);
  return len == 2 && proto[0] == 'h' && proto[1] == '2';
}

void us_internal_listen_socket_ssl_free(struct us_listen_socket_t *ls) {
  /* Accepted sockets carry `ls` in per-SSL ex_data so sni_cb can reach the
   * listener's SNI tree. Those sockets may outlive the listener (server.close()
   * keeps existing connections per Node semantics), so wipe the back-ref now —
   * sni_cb returns OK on NULL. Walk only sockets accepted INTO this listener's
   * group; uWS apps with multiple listeners on one group are scoped by the
   * `== ls` check. */
  if (us_ssl_listener_ex_idx >= 0 && ls->accept_group) {
    for (struct us_socket_t *s = ls->accept_group->head_sockets; s; s = s->next) {
      if (s->ssl && SSL_get_ex_data((SSL *)s->ssl, us_ssl_listener_ex_idx) == ls) {
        SSL_set_ex_data((SSL *)s->ssl, us_ssl_listener_ex_idx, NULL);
      }
    }
    /* Mid-handshake sockets (SSL_in_init → low_prio) are *unlinked* from
     * head_sockets while parked in loop->data.low_prio_head, and they're
     * exactly the population that will run sni_cb on the next tick. Miss them
     * here and sni_cb dereferences `ls` after it's freed. Same group-filter as
     * close_all's drain. */
    struct us_loop_t *lp_loop = ls->accept_group->loop;
    struct us_socket_t *saved_iter = lp_loop->data.low_prio_iterator;
    for (lp_loop->data.low_prio_iterator = lp_loop->data.low_prio_head; lp_loop->data.low_prio_iterator; ) {
      struct us_socket_t *s = lp_loop->data.low_prio_iterator;
      lp_loop->data.low_prio_iterator = s->next;
      if (s->group == ls->accept_group && s->ssl &&
          SSL_get_ex_data((SSL *)s->ssl, us_ssl_listener_ex_idx) == ls) {
        SSL_set_ex_data((SSL *)s->ssl, us_ssl_listener_ex_idx, NULL);
      }
    }
    lp_loop->data.low_prio_iterator = saved_iter;
  }
  if (ls->ssl_ctx) {
    us_internal_ssl_ctx_unref(ls->ssl_ctx);
    ls->ssl_ctx = NULL;
  }
  if (ls->alpn) {
    us_free(ls->alpn);
    ls->alpn = NULL;
    ls->alpn_length = 0;
  }
  if (ls->sni) {
    if (--ls->sni->refs == 0) {
      sni_free(ls->sni->tree, sni_node_destructor);
      us_free(ls->sni);
    }
    ls->sni = NULL;
  }
}

#endif
