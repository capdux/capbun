#pragma once

#include <openssl/pem.h>
#include <openssl/sha.h>
#include <openssl/x509.h>

#ifdef __cplusplus
#define CPPDECL extern "C"

STACK_OF(X509) *us_get_root_extra_cert_instances();
STACK_OF(X509) *us_get_root_system_cert_instances();
STACK_OF(X509) *us_get_openssl_default_certs();

#else
#define CPPDECL extern
#endif

CPPDECL X509_STORE *us_get_default_ca_store();
CPPDECL X509_STORE *us_get_shared_default_ca_store();
CPPDECL void us_set_default_ca_certificates(const char *const *certs, const size_t *lens, size_t count, int has_override);
CPPDECL const uint8_t *us_get_default_ca_store_digest();

// blocked_spkis.cpp
// After X509_verify_cert: X509_V_OK, or the error of a chain that holds a blocked public key.
CPPDECL int us_x509_store_ctx_blocked_key_error(X509_STORE_CTX *ctx, int is_server);
// `hash` is SHA256_DIGEST_LENGTH bytes.
CPPDECL void us_add_blocked_spki_for_testing(const uint8_t *hash, int64_t not_before_limit, int64_t not_after_limit, int has_limits);
CPPDECL void us_clear_blocked_spkis_for_testing();
