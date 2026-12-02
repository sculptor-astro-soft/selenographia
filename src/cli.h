/* Selenographia — línea de comandos sin ventana.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef SL_CLI_H
#define SL_CLI_H

int sl_cli_wants(int argc, char **argv);   /* 1 si hay una acción sin ventana */
int sl_cli_run(int argc, char **argv);

#endif
