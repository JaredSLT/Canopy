#include "canopy/cert.h"

#include "canopy/status.h"

#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/x509.h>

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>

static int file_ready(const char *path)
{
    struct stat st;
    return path != NULL && stat(path, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0;
}

int canopy_x509_fingerprint(void *x509, char *hex, int cap)
{
    X509 *cert = x509;
    unsigned char *der = NULL;
    unsigned char hash[EVP_MAX_MD_SIZE];
    unsigned int hash_len = 0;
    int der_len;
    unsigned int i;
    if (cert == NULL || hex == NULL || cap < 65) {
        return CANOPY_ERR_ARG;
    }
    der_len = i2d_X509(cert, &der);
    if (der_len <= 0 || der == NULL) {
        return CANOPY_ERR_IO;
    }
    if (EVP_Digest(der, (size_t)der_len, hash, &hash_len, EVP_sha256(), NULL) != 1 || hash_len != 32) {
        OPENSSL_free(der);
        return CANOPY_ERR_IO;
    }
    OPENSSL_free(der);
    for (i = 0; i < hash_len; i++) {
        snprintf(hex + (i * 2), 3, "%02x", hash[i]);
    }
    hex[64] = '\0';
    return CANOPY_OK;
}

int canopy_cert_fingerprint(const char *pem_path, char *hex, int cap)
{
    FILE *file;
    X509 *cert;
    int status;
    if (pem_path == NULL) {
        return CANOPY_ERR_ARG;
    }
    file = fopen(pem_path, "r");
    if (file == NULL) {
        return CANOPY_ERR_IO;
    }
    cert = PEM_read_X509(file, NULL, NULL, NULL);
    fclose(file);
    if (cert == NULL) {
        return CANOPY_ERR_IO;
    }
    status = canopy_x509_fingerprint(cert, hex, cap);
    X509_free(cert);
    return status;
}

static int write_pem(const char *cert_path, const char *key_path, X509 *cert, EVP_PKEY *pkey)
{
    BIO *cert_bio;
    BIO *key_bio;
    mode_t old;
    int ok;
    old = umask(0077);
    cert_bio = BIO_new_file(cert_path, "w");
    key_bio = BIO_new_file(key_path, "w");
    ok = cert_bio != NULL && key_bio != NULL && PEM_write_bio_X509(cert_bio, cert) == 1
         && PEM_write_bio_PrivateKey(key_bio, pkey, NULL, NULL, 0, NULL, NULL) == 1;
    BIO_free(cert_bio);
    BIO_free(key_bio);
    umask(old);
    if (!ok) {
        unlink(cert_path);
        unlink(key_path);
        return CANOPY_ERR_IO;
    }
    chmod(cert_path, 0600);
    chmod(key_path, 0600);
    return CANOPY_OK;
}

static int generate(const char *cert_path, const char *key_path)
{
    EVP_PKEY *pkey = NULL;
    X509 *cert = NULL;
    X509_NAME *name;
    ASN1_INTEGER *serial = NULL;
    ASN1_TIME *not_before = NULL;
    ASN1_TIME *not_after = NULL;
    time_t now;
    int status = CANOPY_ERR_IO;
    pkey = EVP_PKEY_Q_keygen(NULL, NULL, "EC", "P-256");
    cert = X509_new();
    serial = ASN1_INTEGER_new();
    if (pkey == NULL || cert == NULL || serial == NULL || ASN1_INTEGER_set(serial, 1) != 1
        || X509_set_serialNumber(cert, serial) != 1 || X509_set_version(cert, 2) != 1) {
        goto done;
    }
    now = time(NULL);
    not_before = ASN1_TIME_new();
    not_after = ASN1_TIME_new();
    if (not_before == NULL || not_after == NULL || ASN1_TIME_set(not_before, now - 60) == NULL
        || ASN1_TIME_set(not_after, now + (time_t)10 * 365 * 24 * 60 * 60) == NULL || X509_set1_notBefore(cert, not_before) != 1
        || X509_set1_notAfter(cert, not_after) != 1 || X509_set_pubkey(cert, pkey) != 1) {
        goto done;
    }
    name = X509_get_subject_name(cert);
    if (name == NULL
        || X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC, (const unsigned char *)"canopy-host", -1, -1, 0) != 1
        || X509_set_issuer_name(cert, name) != 1 || X509_sign(cert, pkey, EVP_sha256()) == 0) {
        goto done;
    }
    status = write_pem(cert_path, key_path, cert, pkey);
done:
    ASN1_TIME_free(not_before);
    ASN1_TIME_free(not_after);
    ASN1_INTEGER_free(serial);
    X509_free(cert);
    EVP_PKEY_free(pkey);
    return status;
}

int canopy_host_cert_ensure(const char *dir, char *cert_path, int cert_cap, char *key_path, int key_cap)
{
    int n;
    if (dir == NULL || dir[0] == '\0' || cert_path == NULL || key_path == NULL || cert_cap < 16 || key_cap < 16) {
        return CANOPY_ERR_ARG;
    }
    n = snprintf(cert_path, (size_t)cert_cap, "%s/host.crt", dir);
    if (n < 0 || n >= cert_cap) {
        return CANOPY_ERR_RANGE;
    }
    n = snprintf(key_path, (size_t)key_cap, "%s/host.key", dir);
    if (n < 0 || n >= key_cap) {
        return CANOPY_ERR_RANGE;
    }
    if (file_ready(cert_path) && file_ready(key_path)) {
        return CANOPY_OK;
    }
    unlink(cert_path);
    unlink(key_path);
    return generate(cert_path, key_path);
}
