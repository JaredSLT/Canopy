#ifndef CANOPY_COMMAND_POLICY_H
#define CANOPY_COMMAND_POLICY_H

#include "canopy/status.h"
#include "canopy/transport.h"

typedef struct canopy_arm {
    int armed;
    int role;
    char operator_name[64];
} canopy_arm;

typedef struct canopy_command_request {
    int mapped;
    int known_http_status;
    char entity_id[128];
    char state[64];
    char domain[32];
    char service[64];
    char value[64];
} canopy_command_request;

typedef struct canopy_command_result {
    int called;
    int http_status;
    char method[8];
    char path[256];
    char body[512];
} canopy_command_result;

/* Refuses before exchange when disarmed, not a commander, unmapped,
 * unavailable, unknown, or a known HTTP 404. A live call is one POST.
 */
int canopy_command_commit(const canopy_arm *arm, const canopy_command_request *req,
                          canopy_transport *transport, canopy_command_result *out);

#endif
