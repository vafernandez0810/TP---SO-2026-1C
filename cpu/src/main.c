#include <commons/config.h>
#include "cpu.h"





int main(int argc, char* argv[]) {
    
    // validarArgumentos(argv);
    t_cpu* cpuInit = inicializarCpu( argc,argv);



    //conexion con el kernel

    int socketScheduler = crearConexion(cpuInit->ipScheduler, cpuInit->puertoScheduler,cpuInit->logger);
    if(socketScheduler != -1){
        log_debug(cpuInit->logger, "kernel Scheduler conectado");
        comunicarse_con_conexion(cpuInit, socketScheduler, "Kernel Scheduler", CPU_KS_HANDSHAKE);
    }
    
        int socketKernelMemory = crearConexion(cpuInit->ipKernelMemory, cpuInit->puertoKernelMemory,cpuInit->logger);
    if(socketKernelMemory != -1){
        log_debug(cpuInit->logger, "kernel Memory conectado");
        comunicarse_con_conexion(cpuInit, socketKernelMemory, "Kernel Memory", CPU_KM_HANDSHAKE);
    }

    int socketMemory = crearConexion(cpuInit->ipMemory, cpuInit->puertoMemory,cpuInit->logger);
    if(socketMemory != -1){
        log_debug(cpuInit->logger, "Memory conectado");
        comunicarse_con_conexion(cpuInit, socketMemory, "Memory Stick", CPU_MS_HANDSHAKE);
    }

    //fetch
    


    //hilo de interrupcion
    int t_error = pthread_create()


    

    

    return 0;
}
