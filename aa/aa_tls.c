/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026-2027 Alex2610. Part of Android Auto for MediaNav, see LICENSES.md. No warranty */
/* see aa_tls.h */
#include <string.h>
#include "aa_tls.h"
#include "mbedtls/ssl.h"
#include "mbedtls/hmac_drbg.h"
#include "mbedtls/pk.h"
#include "mbedtls/x509_crt.h"
/* the library only prints texts of certificates with this: we ask for none */
int aa_snprintf(char *d, size_t n, const char *f, ...) { (void)f; if (n) *d = 0; return -1; }
#define OUTMAX (16384 + 4096)
struct AaTls {
    mbedtls_ssl_context ssl; mbedtls_ssl_config conf; mbedtls_x509_crt crt; mbedtls_pk_context key; mbedtls_hmac_drbg_context rng;
    const unsigned char *in; unsigned inlen, n; int full; unsigned char out[OUTMAX];
};
static int tx(void *p, const unsigned char *b, size_t n) {
    AaTls *t = p; if (n > OUTMAX - t->n) { t->full = 1; return MBEDTLS_ERR_SSL_INTERNAL_ERROR; }
    memcpy(t->out + t->n, b, n); t->n += n; return (int)n;
}
static int rx(void *p, unsigned char *b, size_t n) {
    AaTls *t = p; if (!t->inlen) return MBEDTLS_ERR_SSL_WANT_READ;
    if (n > t->inlen) n = t->inlen;
    memcpy(b, t->in, n); t->in += n; t->inlen -= n; return (int)n;
}
/* ChaCha20 first: without special instructions it is faster than AES. The phone picks */
static const int suites[] = {
    MBEDTLS_TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256, MBEDTLS_TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256,
    MBEDTLS_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256, MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256,
    MBEDTLS_TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384, MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384,
    MBEDTLS_TLS_RSA_WITH_AES_128_GCM_SHA256, MBEDTLS_TLS_RSA_WITH_AES_256_GCM_SHA384, 0 };
AaTls *aa_tls_open(const char *cert, unsigned certlen, const char *key, unsigned keylen, const void *seed, unsigned seedlen, int *err) {
    int r; AaTls *t = aa_calloc(1, sizeof *t); if (!t) { *err = MBEDTLS_ERR_SSL_ALLOC_FAILED; return 0; }
    mbedtls_ssl_init(&t->ssl); mbedtls_ssl_config_init(&t->conf); mbedtls_x509_crt_init(&t->crt); mbedtls_pk_init(&t->key); mbedtls_hmac_drbg_init(&t->rng);
    if ((r = mbedtls_hmac_drbg_seed_buf(&t->rng, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), seed, seedlen))) goto bad;
    if ((r = mbedtls_x509_crt_parse(&t->crt, (const unsigned char *)cert, certlen))) goto bad;
    if ((r = mbedtls_pk_parse_key(&t->key, (const unsigned char *)key, keylen, 0, 0))) goto bad;
    if ((r = mbedtls_pk_check_pair(&t->crt.pk, &t->key))) goto bad;
    if ((r = mbedtls_ssl_config_defaults(&t->conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT))) goto bad;
    /* The certificate of the phone is not checked: like the other open head units, we have nothing to check it against. The link is a cable */
    mbedtls_ssl_conf_authmode(&t->conf, MBEDTLS_SSL_VERIFY_NONE);
    mbedtls_ssl_conf_rng(&t->conf, mbedtls_hmac_drbg_random, &t->rng);
    mbedtls_ssl_conf_ciphersuites(&t->conf, suites);
    if ((r = mbedtls_ssl_conf_own_cert(&t->conf, &t->crt, &t->key))) goto bad;
    if ((r = mbedtls_ssl_setup(&t->ssl, &t->conf))) goto bad;
    mbedtls_ssl_set_bio(&t->ssl, t, tx, rx, 0);
    *err = 0; return t;
bad:
    *err = r; aa_tls_close(t); return 0;
}
void aa_tls_close(AaTls *t) {
    if (!t) return;
    mbedtls_ssl_free(&t->ssl); mbedtls_ssl_config_free(&t->conf); mbedtls_x509_crt_free(&t->crt); mbedtls_pk_free(&t->key); mbedtls_hmac_drbg_free(&t->rng); aa_free(t);
}
int aa_tls_handshake(AaTls *t, const unsigned char *in, unsigned inlen, const unsigned char **out, unsigned *outlen) {
    int r; t->in = in; t->inlen = inlen; t->n = 0;
    r = mbedtls_ssl_handshake(&t->ssl); *out = t->out; *outlen = t->n;
    return !r ? 1 : r == MBEDTLS_ERR_SSL_WANT_READ ? 0 : r;
}
int aa_tls_encrypt(AaTls *t, const unsigned char *in, unsigned inlen, const unsigned char **out, unsigned *outlen) {
    unsigned done = 0; t->n = 0;
    while (done < inlen) { int r = mbedtls_ssl_write(&t->ssl, in + done, inlen - done); if (r < 0) return r; done += r; }
    *out = t->out; *outlen = t->n; return 0;
}
int aa_tls_decrypt(AaTls *t, const unsigned char *in, unsigned inlen, unsigned char *out, unsigned cap) {
    unsigned n = 0; t->in = in; t->inlen = inlen; t->n = 0;
    for (;;) {
        int r; if (n == cap) return mbedtls_ssl_get_bytes_avail(&t->ssl) || t->inlen ? MBEDTLS_ERR_SSL_BUFFER_TOO_SMALL : (int)n;
        r = mbedtls_ssl_read(&t->ssl, out + n, cap - n);
        if (r == MBEDTLS_ERR_SSL_WANT_READ) return (int)n;
        if (r <= 0) return r ? r : MBEDTLS_ERR_SSL_CONN_EOF;
        n += r;
    }
}
const char *aa_tls_suite(AaTls *t) { return mbedtls_ssl_get_ciphersuite(&t->ssl); }
