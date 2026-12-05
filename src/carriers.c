#include <string.h>

#include "carriers.h"

typedef struct {
    const char *slug;
    const char *name;
} Carrier;

static const Carrier table[] = {
    { "dhl", "DHL Express" },
    { "ups", "UPS" },
    { "fedex", "FedEx" },
    { "usps", "USPS" },
    { "amazon", "Amazon Logistics" },
    { "canada-post", "Canada Post" },
    { "royal-mail", "Royal Mail" },
    { "evri", "Evri" },
    { "dpd-uk", "DPD UK" },
    { "dpd-de", "DPD Germany" },
    { "deutsche-post", "Deutsche Post" },
    { "dhl-global-mail", "DHL Global Mail" },
    { "dhl-pl", "DHL Poland" },
    { "dpd-pl", "DPD Poland" },
    { "inpost-pl", "InPost" },
    { "poczta-polska", "Poczta Polska" },
    { "hermes-de", "Hermes Germany" },
    { "australia-post", "Australia Post" },
    { "postnl", "PostNL" },
    { "gls-group", "GLS" },
    { "tnt", "TNT" },
    { "aramex", "Aramex" },
    { "cainiao", "AliExpress/Cainiao" },
    { "china-post", "China Post" },
    { "japan-post", "Japan Post" },
    { "ontrac", "OnTrac" },
    { "purolator", "Purolator" }
};

#define NCARRIERS (sizeof(table) / sizeof(table[0]))

uint8_t carrier_count(void)
{
    return (uint8_t)NCARRIERS;
}

const char *carrier_slug(uint8_t i)
{
    return table[i].slug;
}

const char *carrier_display(uint8_t i)
{
    return table[i].name;
}

const char *carrier_name(const char *slug)
{
    uint8_t i;

    for (i = 0; i < NCARRIERS; i++)
        if (strcmp(table[i].slug, slug) == 0)
            return table[i].name;
    return slug;
}
