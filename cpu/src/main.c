#include <commons/config.h>
#include "./utils/utils.h"
#include "conexion.h"
int main(int argc, char* argv[]) {

    validarArgumentos(argc);

    t_config* config =  config_create(argv[1]);
    char *logLevel = config_get_string_value(config, "LOG_LEVEL");
 
    char *ipScheduler = config_get_string_value(config, "IP_SCHEDULER");
    char *puertoScheduler = config_get_string_value(config, "PUERTO_SCHEDULER");

    char *ipKernelMemory = config_get_string_value(config, "IP_KERNEL_MEMORY");
    char *puertoKernelMemory = config_get_string_value(config, "PUERTO_KERNEL_MEMORY");

    char *ipMemory = config_get_string_value(config, "IP_MEMORY");
    char *puertoMemory = config_get_string_value(config, "PUERTO_MEMORY");


    char buffer[50] = "Cpu_";
    strcat(buffer, argv[2]);
    strcat(buffer, "_log.log");
    t_log* logger =crearLog(buffer, "CPU" ,logLevelFromString(logLevel));
    log_debug(logger, "CPU INICIANDO...");

    //conexion con el kernel

    int socketScheduler = crearConexion(ipScheduler, puertoScheduler,logger);
    if(socketScheduler != -1){
        log_debug(logger, "kernel Scheduler conectado");

    }
        int socketKernelMemory = crearConexion(ipKernelMemory, puertoKernelMemory,logger);
    if(socketKernelMemory != -1){
        log_debug(logger, "kernel Memory conectado");

    }

    int socketMemory = crearConexion(ipMemory, puertoMemory,logger);
    if(socketMemory != -1){
        log_debug(logger, "Memory conectado");

    }


    // log_debug(logger, sizeof(argv));



    

    return 0;
}
