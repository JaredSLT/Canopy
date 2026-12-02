#ifndef CANOPY_CLIENT_LINK_H
#define CANOPY_CLIENT_LINK_H

typedef struct canopy_link canopy_link;

/* pinned NULL or "" keeps the socket open and records the peer fingerprint.
 * A different fingerprint closes the socket and returns CANOPY_ERR_DENIED.
 */
int canopy_link_open(canopy_link **out, const char *host, int port, const char *pinned);
int canopy_link_request(canopy_link *link, const char *json, char *response, int cap);
void canopy_link_close(canopy_link *link);
const char *canopy_link_fingerprint(const canopy_link *link);

int canopy_client_config_default_path(char *buf, int cap);
int canopy_client_config_load(const char *path, char *host, int host_cap, int *port, char *fingerprint, int fp_cap);
int canopy_client_config_save(const char *path, const char *host, int port, const char *fingerprint);

#endif
