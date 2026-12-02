#include "canopy/status.h"

const char *canopy_status_text(int status)
{
    switch (status) {
    case CANOPY_OK:
        return "ok";
    case CANOPY_ERR_ARG:
        return "bad argument";
    case CANOPY_ERR_NOT_FOUND:
        return "not found";
    case CANOPY_ERR_DENIED:
        return "denied";
    case CANOPY_ERR_CONFLICT:
        return "conflict";
    case CANOPY_ERR_STATE:
        return "bad state";
    case CANOPY_ERR_IO:
        return "io error";
    case CANOPY_ERR_EXISTS:
        return "already exists";
    case CANOPY_ERR_RANGE:
        return "out of range";
    case CANOPY_ERR_HTTP:
        return "http error";
    default:
        return "unknown";
    }
}
