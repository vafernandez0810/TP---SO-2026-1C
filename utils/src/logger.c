// Todo lo referido a iniciar/finalizar el logger
#include "logger.h"
#include <string.h>
#include <commons/log.h>
#include <stdio.h>     

t_log_level logLevelFromString(char* str){
    if(strcmp(str, "LOG_LEVEL_TRACE") == 0 ) return LOG_LEVEL_TRACE;
    if(strcmp(str, "LOG_LEVEL_DEBUG") == 0 ) return LOG_LEVEL_DEBUG;
    if(strcmp(str, "LOG_LEVEL_INFO") == 0 ) return LOG_LEVEL_INFO;
    if(strcmp(str, "LOG_LEVEL_WARNING") == 0 ) return LOG_LEVEL_WARNING;
    if(strcmp(str, "LOG_LEVEL_ERROR") == 0 ) return LOG_LEVEL_ERROR;
    return LOG_LEVEL_INFO;

}