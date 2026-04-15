#include <commons/config.h>
#include "./utils/utils.h"
#include "conexion.h"

int main(int argc, char* argv[]) {
    validarArgumentos(argc);

    t_config* config =  config_create(argv[1]);
    char *logLevel = config_get_string_value(config, "LOG_LEVEL");
    char *ipScheduler = config_get_string_value(config, "IP_SCHEDULER");
    char *puertoScheduler = config_get_string_value(config, "PUERTO_SCHEDULER");


    t_log* logger =crearLog("IO_log.log", "IO" ,logLevelFromString(logLevel));
    log_debug(logger, "IO INICIANDO...");


    

    int socketScheduler = crearConexion(ipScheduler, puertoScheduler,logger);
    if(socketScheduler != -1){
        log_debug(logger, "kernel Scheduler conectado");

    }
    
    return 0;
}
