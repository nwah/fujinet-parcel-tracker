#include <string.h>

#include "status.h"

/* NUL-separated "slug\0label\0" pairs, ended by an empty slug. */
static const char table[] =
    "info-recieved\0Package information received\0"
    "accepted\0Package accepted\0"
    "in_transit\0Package in transit\0"
    "in_transit_arrived\0In transit - Arrived at the waypoint\0"
    "in_transit_left\0In transit - Departed waypoint\0"
    "in_transit_export_soon\0Preparing to leave origin country\0"
    "in_transit_delay\0Delayed in transit\0"
    "in_transit_rerouted\0Handed to another carrier\0"
    "export\0Exported from the departure country\0"
    "import\0Imported to the country of destination\0"
    "customs_arrived\0Arrived at customs\0"
    "customs_process\0Customs clearance in progress\0"
    "customs-taxes-applied\0Customs duties applied\0"
    "customs-taxes-paid\0Customs duties paid\0"
    "customs_left\0Customs clearance complete\0"
    "arrived-destination\0Arrived at destination facility\0"
    "arrived\0Arrived at the office of destination\0"
    "arrived_pickup\0Package is ready for pick-up\0"
    "soon_delivery\0Being prepared for delivery\0"
    "in_delivery\0Out for delivery\0"
    "delivered\0Package delivered\0"
    "delivery-fail\0Delivery attempt failed\0"
    "in_storage\0Package stored in warehouse\0"
    "return\0Being returned to the sender\0";

const char *status_label(const char *cls)
{
    const char *p;

    if (strncmp(cls, "icon ", 5) == 0)
        cls += 5;
    for (p = table; *p; ) {
        if (strcmp(p, cls) == 0)
            return p + strlen(p) + 1;
        p += strlen(p) + 1;
        p += strlen(p) + 1;
    }
    return 0;
}
