#ifndef CANOPY_CERT_H
#define CANOPY_CERT_H

/* Writes host.crt and host.key (mode 0600) when either file is missing. */
int canopy_host_cert_ensure(const char *dir, char *cert_path, int cert_cap, char *key_path, int key_cap);

/* Lowercase SHA-256 hex of the certificate DER, 64 characters. */
int canopy_cert_fingerprint(const char *pem_path, char *hex, int cap);

/* x509 is an OpenSSL X509 pointer. */
int canopy_x509_fingerprint(void *x509, char *hex, int cap);

#endif
