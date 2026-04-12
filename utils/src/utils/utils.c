#include "utils.h"
#include <commons/string.h>
t_log * logGlobal;

void validarArgumentos(char* argv[]){
    if(string_array_size(argv) <3){
        log_debug(logGlobal, "Error faltan parametros");
        exit(1);
    }
    return 1;
}

t_log* crearLog(char * 	file, char * process_name, t_log_level level){
    t_log * logger = log_create (file, process_name, true, level );
    logGlobal = logger;
    return logger;
}

