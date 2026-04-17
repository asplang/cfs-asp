#include "cfe_tbl_filedef.h"
#include "asp_table.h"

/* Asp configuration table image content. */
ASP_ConfigTable_t AspConfigTable =
{
    /* Default step limit. Use 0 for no limiting. */
    0,

    /* Engine configurations. */
    {
        /* Engine #0. */
        {
            /* Data entry count. */
            2048,

            /* Code Page Count. */
            16,

            /* Code Page Size. */
            256,

            /* Enable. */
            1,
        },

        #if 0

        /* Engine #1. */
        {
            /* Data entry count. */
            2048,

            /* Code Page Count. */
            16,

            /* Code Page Size. */
            256,

            /* Enable. */
            1,
        },

        /* ... */

        #endif
    }
};

/* The macro below identifies:
 *    1) the data structure type to use as the table image format
 *    2) the name of the table to be placed into the cFE Table File Header
 *    3) a brief description of the contents of the file image
 *    4) the desired name of the table image binary file that is cFE compatible
 */
CFE_TBL_FILEDEF
    (AspConfigTable, ASP.ConfigTable,
     Asp configuration, asp_config.tbl)
