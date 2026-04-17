#include <commons/config.h>
#include "./utils/utils.h"
#include "cpu.h"
int main(int argc, char* argv[]) {
    
    validarArgumentos(argv);
    t_cpu* cpuInit = inicializarCpu( argc,argv);


    //conexion con el kernel

    int socketScheduler = crearConexion(cpuInit->ipScheduler, cpuInit->puertoScheduler,cpuInit->logger);
    if(socketScheduler != -1){
        log_debug(cpuInit->logger, "kernel Scheduler conectado");

    }
        int socketKernelMemory = crearConexion(cpuInit->ipKernelMemory, cpuInit->puertoKernelMemory,cpuInit->logger);
    if(socketKernelMemory != -1){
        log_debug(cpuInit->logger, "kernel Memory conectado");

    }

    int socketMemory = crearConexion(cpuInit->ipMemory, cpuInit->puertoMemory,cpuInit->logger);
    if(socketMemory != -1){
        log_debug(cpuInit->logger, "Memory conectado");

    }


    // log_debug(logger, sizeof(argv));



    

    return 0;
}
