#include <commons/config.h>
#include "cpu.h"





int main(int argc, char* argv[]) {
        // ── 1. Conexiones (secuencial) ────────────────────

     t_cpu* cpu = inicializarCpu(argc, argv);
  

    // ──  Kernel Scheduler ──────────────────────────────
    cpu->socket_scheduler= crearConexion(cpu->ipScheduler, cpu->puertoScheduler, cpu->logger , "CPU",CPU_KS_HANDSHAKE);
    if(cpu->socket_scheduler != -1){
        log_debug(cpu->logger,"Hilo Kernel Scheduler lanzado");
        t_paquete * paquete = crear_paquete(CPU_KS_HANDSHAKE);

        comunicarse_con_conexion(cpu, cpu->socket_scheduler,paquete,"kernel scheduler", CPU_KS_HANDSHAKE );
    }
    // ── Kernel Memory ─────────────────────────────────
    cpu->socket_kernel_memory= crearConexion(cpu->ipKernelMemory, cpu->puertoKernelMemory, cpu->logger, "Kernel_Memory", CPU_KM_HANDSHAKE);
    if(cpu->socket_kernel_memory != -1){
        log_debug(cpu->logger,"Kernel Memory conectado");
        t_paquete * paquete = crear_paquete(CPU_KM_REQUEST);
        // agregar_a_paquete(paquete, cpu->pid_proceso, strlen(cpu->pid_proceso)+1);
                agregar_a_paquete(paquete, "0", strlen("0")+1);

        comunicarse_con_conexion(cpu, cpu->socket_kernel_memory, paquete,"kernel Memory", CPU_KM_HANDSHAKE );

    }
    // ── Memory ───────────────────────────────────────
    cpu->socket_memory= crearConexion(cpu->ipMemory, cpu->puertoMemory, cpu->logger , "Memory",CPU_KS_HANDSHAKE);
    if(cpu->socket_memory != -1){
        log_debug(cpu->logger,"Memory conectado");
        t_paquete * paquete = crear_paquete(CPU_KS_HANDSHAKE);

        comunicarse_con_conexion(cpu, cpu->socket_memory,paquete,"Memory", CPU_KS_HANDSHAKE );

    }



    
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


/*
    if (socketScheduler != -1) {
        t_hilo_conexion_args* args_ks = malloc(sizeof(t_hilo_conexion_args));
        args_ks->cpu    = cpu;
        args_ks->socket = socketScheduler;
        args_ks->modulo = "Kernel Scheduler";

        if (pthread_create(&hilo_scheduler, NULL, hilo_escuchar_scheduler, args_ks) != 0) {
            log_error(cpu->logger, "Error al crear hilo del Kernel Scheduler");
            free(args_ks);
        } else {
            log_debug(cpu->logger,"Hilo Kernel Scheduler lanzado");
        }
    }*/

    
    /*
    pthread_t hilo_km;

    if (socketKernelMemory != -1) {
        t_hilo_conexion_args* args_km = malloc(sizeof(t_hilo_conexion_args));
        args_km->cpu    = cpu;
        args_km->socket = socketKernelMemory;
        args_km->modulo = "Kernel Memory";

        if (pthread_create(&hilo_km, NULL, hilo_escuchar_kernel_memory, args_km) != 0) {
            log_error(cpu->logger, "Error al crear hilo del Kernel Memory");
            free(args_km);
        } else {
            log_debug(cpu->logger, "Hilo Kernel Memory lanzado");
        }
    }
    */

    
    /*
    pthread_t hilo_memory;

    if (socketMemory != -1) {
        t_hilo_conexion_args* args_ms = malloc(sizeof(t_hilo_conexion_args));
        args_ms->cpu    = cpu;
        args_ms->socket = socketMemory;
        args_ms->modulo = "Memory";

        if (pthread_create(&hilo_memory, NULL, hilo_escuchar_memory, args_ms) != 0) {
            log_error(cpu->logger, "Error al crear hilo de Memory");
            free(args_ms);
        } else {
            log_debug(cpu->logger, "Hilo Memory lanzado");
        }
    }
    
   
    // El main queda vivo esperando que el hilo del Scheduler termine.
    // Ese hilo es el "dueño" del ciclo de vida de la CPU.
    // KM y Memory se detachan porque son auxiliares.
    pthread_detach(hilo_km);
    pthread_detach(hilo_memory);
    pthread_join(hilo_scheduler, NULL);  // bloquea hasta que el Scheduler
                                         // mande PEDIDO_DESCONEXION
 */