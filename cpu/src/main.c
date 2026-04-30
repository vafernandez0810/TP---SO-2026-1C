#include <commons/config.h>
#include "cpu.h"





int main(int argc, char* argv[]) {
    
    // validarArgumentos(argv);
    t_cpu* cpuInit = inicializarCpu( argc,argv);
    pthread_t hilo_instrucciones;
    pthread_t interrupcion_hilo;



    //conexion con el kernel

    cpuInit->socket_scheduler= crearConexion(cpuInit->ipScheduler, cpuInit->puertoScheduler,cpuInit->logger);
    if(cpuInit->socket_scheduler != -1){
        log_debug(cpuInit->logger, "kernel Scheduler conectado");
        comunicarse_con_conexion(cpuInit, cpuInit->socket_scheduler, "Kernel Scheduler", CPU_KS_HANDSHAKE);
    }
    
    cpuInit->socket_kernel_memory = crearConexion(cpuInit->ipKernelMemory, cpuInit->puertoKernelMemory,cpuInit->logger);
    if(cpuInit->socket_kernel_memory  != -1){
        log_debug(cpuInit->logger, "kernel Memory conectado");
        comunicarse_con_conexion(cpuInit, cpuInit->socket_kernel_memory , "Kernel Memory", CPU_KM_HANDSHAKE);
    }

    cpuInit->socket_memory = crearConexion(cpuInit->ipMemory, cpuInit->puertoMemory,cpuInit->logger);
    if(cpuInit->socket_memory != -1){
        log_debug(cpuInit->logger, "Memory conectado");
        comunicarse_con_conexion(cpuInit, cpuInit->socket_memory, "Memory Stick", CPU_MS_HANDSHAKE);
    }


    //fetch
    int t_error_instruccion = pthread_create(&hilo_instrucciones, NULL, hiloAtenderInstruccion, cpuInit);


    //hilo de interrupcion
    //  int t_error_interrupcion = pthread_create(&interrupcion_hilo, NULL, hiloAtenderInterrupcion, cpuInit);


    

    

    return 0;
}
