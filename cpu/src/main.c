
#include <commons/config.h>
#include <pthread.h>
#include "cpu.h"

int main(int argc, char* argv[])
{
    if (argc != 3) {
        printf("Uso: ./bin/cpu [config] [id_cpu]\n");
        return EXIT_FAILURE;
    }

    t_cpu* cpu = inicializarCpu(argc, argv);
    verificar_cpu(cpu);

    // Conectar al Scheduler
    cpu->socket_scheduler = crear_conexion(cpu->ipScheduler,cpu->puertoScheduler);
    
    if (cpu->socket_scheduler == -1) {
        log_error(cpu->logger, "No pude conectarme al Scheduler"); return EXIT_FAILURE;
    }

    t_paquete* hs_ks = crear_paquete(CPU_KS_HANDSHAKE);
    enviar_paquete(hs_ks, cpu->socket_scheduler);
    eliminar_paquete(hs_ks);
    log_info(cpu->logger, "Handshake enviado al Scheduler");

    t_paquete* paqueteID = crear_paquete(CPU_ID);
    agregar_a_paquete(paqueteID,&(cpu->idCpu), sizeof(int));
    enviar_paquete(paqueteID, cpu->socket_scheduler);
    eliminar_paquete(paqueteID);
    log_info(cpu->logger, "ID enviado de la cpu enviado ");


    // Conectar a KernelMemory
    cpu->socket_kernel_memory = crear_conexion(cpu->ipKernelMemory,cpu->puertoKernelMemory);

    if (cpu->socket_kernel_memory == -1) {
        log_error(cpu->logger, "No pude conectarme al Kernel Memory");return EXIT_FAILURE;
    }

    t_paquete* hs_km = crear_paquete(CPU_KM_HANDSHAKE);
    enviar_paquete(hs_km, cpu->socket_kernel_memory);
    eliminar_paquete(hs_km);
    log_info(cpu->logger, "Handshake enviado al Kernel Memory");

    // Lanzar hilos
    pthread_t th_scheduler, th_ciclo;

    pthread_create(&th_scheduler, NULL, hilo_scheduler, cpu);
    pthread_create(&th_ciclo,     NULL, hilo_ciclo_cpu, cpu);

    pthread_detach(th_scheduler);
    pthread_join(th_ciclo, NULL);

    log_info(cpu->logger, "CPU finalizada");
    return 0;
}
