/* Runs write_dropdown_list on a copy of an ini: the first run must change only the ColorFilter list, the second
 * must leave the file as it is. */
#include "filters.c"
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    snprintf(g_ini, sizeof g_ini, "%s", argv[1]);
    snprintf(g_log, sizeof g_log, "%s", argv[2]);
    write_dropdown_list();
    return 0;
}
