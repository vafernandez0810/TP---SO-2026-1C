#include <utils/hello.h>
#include <commons/config.h>
#include "./utils/utils.h"
#include "conexion.h"

int main(int argc, char* argv[]) {

    //validarArgumentos(argv);
      

    t_config* config =  config_create(argv[1]);
    char *logLevel = config_get_string_value(config, "LOG_LEVEL");
 
    char *ipScheduler = config_get_string_value(config, "IP_SCHEDULER");
    char *puertoScheduler = config_get_string_value(config, "PUERTO_SCHEDULER");


    char buffer[50] = "IO_log.log";
    t_log* logger =crearLog(buffer, "IO" ,log_level_from_string(logLevel));
    log_debug(logger, "IO INICIANDO...");

    

    int socketScheduler = crearConexion(ipScheduler, puertoScheduler,logger);
    if(socketScheduler != -1){
        log_debug(logger, "kernel Scheduler conectado");

    }
    
    return 0;
}
