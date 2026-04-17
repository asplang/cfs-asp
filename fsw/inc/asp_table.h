#ifndef _asp_table_h_
#define _asp_table_h_

#include <cfe.h>

#ifndef ASP_MAX_ENGINES
#define ASP_MAX_ENGINES 1
#endif

#if ASP_MAX_ENGINES < 1 || ASP_MAX_ENGINES > 32
#error Invalid value for ASP_MAX_ENGINES; must be between 1 and 32
#endif

typedef struct
{
    /* Number of data entries. Each entry is 16 bytes. */
    uint32 dataEntryCount;

    /* Number of pages to read code into. */
    uint8 pageCount;

    /* Size of each code page. */
    uint32 pageSize;

    /* Initially enabled. */
    uint8 enabled; /* 0 = initially disabled; 1 = initially enabled */

} ASP_EngineConfig_t;

typedef struct
{
    /* Default step limit. Zero disables step limiting. */
    uint32 defaultStepLimit;

    /* Script engine configurations. */
    ASP_EngineConfig_t engineConfigs[ASP_MAX_ENGINES];

} ASP_ConfigTable_t;

#endif
