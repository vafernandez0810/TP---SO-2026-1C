#ifndef UTILS_HELLO_H_
#define UTILS_HELLO_H_
#include <commons/string.h>
#include <commons/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


t_log* crearLog(char * 	file, char * process_name, t_log_level level);
void validarArgumentos(int argc);
t_log_level logLevelFromString(char* str);


#endif
