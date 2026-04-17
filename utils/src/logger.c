// Todo lo referido a iniciar/finalizar el logger
#include "logger.h"
#include <string.h>
#include <commons/log.h>
#include <stdio.h>     

t_log_level logLevelFromString(char* str){
    if(strcmp(str, "TRACE") == 0 ) return LOG_LEVEL_TRACE;
    if(strcmp(str, "DEBUG") == 0 ) return LOG_LEVEL_DEBUG;
    if(strcmp(str, "INFO") == 0 ) return LOG_LEVEL_INFO;
    if(strcmp(str, "WARNING") == 0 ) return LOG_LEVEL_WARNING;
    if(strcmp(str, "ERROR") == 0 ) return LOG_LEVEL_ERROR;
    return LOG_LEVEL_INFO;

}