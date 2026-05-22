#include <commons/config.h>
#include "cpu.h"





int main(int argc, char* argv[]) {
        // ── 1. Conexiones (secuencial) ────────────────────

    t_cpu* cpu = inicializarCpu(argc, argv);
    verificar_cpu(cpu);

    iniciarlizarConexionScheduler(cpu);
    iniciarlizarConexionesKernelMemory(cpu);
    iniciarlizarConexionesMemory(cpu);

    // ──  Kernel Scheduler ──────────────────────────────
    // cpu->socket_scheduler= crearConexion(cpu->ipScheduler, cpu->puertoScheduler, cpu->logger , "CPU",CPU_KS_HANDSHAKE);
    // if(cpu->socket_scheduler != -1){
    //     log_debug(cpu->logger,"Hilo Kernel Scheduler lanzado");
    //     t_paquete * paquete = crear_paquete(CPU_KS_HANDSHAKE);

    //     comunicarse_con_conexion(cpu, cpu->socket_scheduler,paquete,"kernel scheduler" );
    // }
    // ── Kernel Memory ─────────────────────────────────
    // cpu->socket_kernel_memory= crearConexion(cpu->ipKernelMemory, cpu->puertoKernelMemory, cpu->logger, "Kernel_Memory", CPU_KM_HANDSHAKE);
    // if(cpu->socket_kernel_memory != -1){
    //     log_debug(cpu->logger,"Kernel Memory conectado");
    //     int pid = 0;
    //     t_paquete * paquete = crear_paquete(KM_GET_CONTEXTO);
    //     // agregar_a_paquete(paquete, cpu->pid_proceso, strlen(cpu->pid_proceso)+1);
    //     agregar_a_paquete(paquete, &pid, sizeof(int));

    //     comunicarse_con_conexion(cpu, cpu->socket_kernel_memory, paquete,"kernel Memory" );

    // }
    // // ── Memory ───────────────────────────────────────
    // cpu->socket_memory= crearConexion(cpu->ipMemory, cpu->puertoMemory, cpu->logger , "Memory",CPU_KS_HANDSHAKE);
    // if(cpu->socket_memory != -1){
    //     log_debug(cpu->logger,"Memory conectado");
    //     t_paquete * paquete = crear_paquete(CPU_KS_HANDSHAKE);
    //     comunicarse_con_conexion(cpu, cpu->socket_memory,paquete,"Memory" );
    // }




    // ── 4. Lanzar hilos ───────────────────────────────

    pthread_t  hilo_instrucciones;
    pthread_t interrupciones;
    //fetch
    int t_error_instruccion = pthread_create(&hilo_instrucciones, NULL, hiloAtenderInstruccion, cpu);


    //hilo de interrupcion
     int t_error_interrupcion = pthread_create(&interrupciones, NULL, hiloAtenderInterrupcion, cpu);


    log_info(cpu->logger, "CPU finalizada");

    // el main se queda acá hasta que ambos hilos terminen
    pthread_join(hilo_instrucciones, NULL);
    pthread_join(interrupciones,     NULL);


    return 0;
}

