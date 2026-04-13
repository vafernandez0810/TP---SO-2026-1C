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


t_log_level logLevelFromString(char* str){
    if(strcmp(str, "LOG_LEVEL_TRACE") == 0 ) return LOG_LEVEL_TRACE;
    if(strcmp(str, "LOG_LEVEL_DEBUG") == 0 ) return LOG_LEVEL_DEBUG;
    if(strcmp(str, "LOG_LEVEL_INFO") == 0 ) return LOG_LEVEL_INFO;
    if(strcmp(str, "LOG_LEVEL_WARNING") == 0 ) return LOG_LEVEL_WARNING;
    if(strcmp(str, "LOG_LEVEL_ERROR") == 0 ) return LOG_LEVEL_ERROR;
    return LOG_LEVEL_INFO;

}
