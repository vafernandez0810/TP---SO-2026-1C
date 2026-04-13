#ifndef UTILS_HELLO_H_
#define UTILS_HELLO_H_

#include <commons/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


t_log* crearLog(char * 	file, char * process_name, t_log_level level);
void validarArgumentos(char* argv[]);
t_log_level logLevelFromString(char* str);


#endif
