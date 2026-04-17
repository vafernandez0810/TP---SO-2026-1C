#ifndef SUELTOS_H_
#define SUELTOS_H_

#include <commons/log.h>     // Para t_log
#include <commons/config.h>  // Para t_config
#include <stdlib.h>          // Para exit
#include <pthread.h>    // para los hilos
#include <strings.h>

t_log_level logLevelFromString(char* str);

#endif