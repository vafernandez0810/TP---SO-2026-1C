#include "cpu.h"



t_cpu *  inicializarCpu(int argc, char* argv[]){
    t_cpu * cpuInit = malloc(sizeof(t_cpu));

    cpuInit->config =  config_create(argv[1]);
    cpuInit->logLevel = config_get_string_value(cpuInit->config, "LOG_LEVEL");
    cpuInit->ipScheduler = config_get_string_value(cpuInit->config, "IP_SCHEDULER");
    cpuInit->puertoScheduler = config_get_string_value(cpuInit->config, "PUERTO_SCHEDULER");

    cpuInit->ipKernelMemory = config_get_string_value(cpuInit->config, "IP_KERNEL_MEMORY");
    cpuInit->puertoKernelMemory = config_get_string_value(cpuInit->config, "PUERTO_KERNEL_MEMORY");

    cpuInit->ipMemory = config_get_string_value(cpuInit->config, "IP_MEMORY");
    cpuInit->puertoMemory = config_get_string_value(cpuInit->config, "PUERTO_MEMORY");


    char buffer[50] = "Cpu_";
    strcat(buffer, argv[2]);
    strcat(buffer, "_log.log");
    cpuInit->logger= log_create (buffer, "[CPU]", 1, logLevelFromString(cpuInit->logLevel));
    log_debug(cpuInit->logger, "CPU INICIANDO...");

    



    return cpuInit;
}