#ifndef IO_H_
#define IO_H_

#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "utils.h"

typedef struct {
    t_log*    logger;
    t_config* config;
    char*     log_level;
    char*     ip_scheduler;
    char*     puerto_scheduler;
    char*     tipo;           /* "STDIN", "STDOUT" o "SLEEP" */
} t_io;

t_io* inicializar_io(int argc, char* argv[]);
void  verificar_io(t_io* io);
void  enviar_conexion(t_io* io);

#endif


