#include <commons/config.h>
#include "cpu.h"





int main(int argc, char* argv[]) {
    
     t_cpu* cpu = inicializarCpu(argc, argv);
    pthread_t  hilo_instrucciones;
    // ── Hilo 1: Ker nel Scheduler ──────────────────────────────
    int socketScheduler = crearConexion(cpu->ipScheduler, cpu->puertoScheduler, cpu->logger , "CPU");

    pthread_t hilo_scheduler;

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
    }

    // ── Hilo 2: Kernel Memory ─────────────────────────────────
    int socketKernelMemory = crearConexion(cpu->ipKernelMemory, cpu->puertoKernelMemory, cpu->logger, "Kernel_Memory");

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

    // ── Hilo 3: Memory ───────────────────────────────────────
    int socketMemory = crearConexion(cpu->ipMemory, cpu->puertoMemory, cpu->logger , "Memory");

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

    log_info(cpu->logger, "CPU finalizada");


    //fetch
    int t_error_instruccion = pthread_create(&hilo_instrucciones, NULL, hiloAtenderInstruccion, cpu);


    //hilo de interrupcion
    //  int t_error_interrupcion = pthread_create(&interrupcion_hilo, NULL, hiloAtenderInterrupcion, cpuInit);


    

    

    return 0;
}
