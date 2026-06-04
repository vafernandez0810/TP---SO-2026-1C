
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
    cpu->socket_scheduler = iniciarlizarConexion(cpu->ipScheduler, cpu->puertoScheduler, "modulo scheduler",CPU_KS_HANDSHAKE, cpu->logger);
    t_paquete* paqueteID = crear_paquete(CPU_ID);
    agregar_a_paquete(paqueteID,&(cpu->idCpu), sizeof(int));
    enviar_paquete(paqueteID, cpu->socket_scheduler);
    eliminar_paquete(paqueteID);


    // Conectar a KernelMemory
    cpu->socket_kernel_memory = iniciarlizarConexion(cpu->ipKernelMemory, cpu->puertoKernelMemory, "modulo Memory",CPU_KM_HANDSHAKE, cpu->logger);
    t_paquete* paqueteID = crear_paquete(CPU_ID);
    agregar_a_paquete(paqueteID,&(cpu->idCpu), sizeof(int));
    enviar_paquete(paqueteID, cpu->socket_kernel_memory);
    eliminar_paquete(paqueteID);


    // conectar con memory stick
     cpu->socket_memory = iniciarlizarConexion(cpu->ipMemory, cpu->puertoMemory, "Memory stick",CPU_MS_HANDSHAKE, cpu->logger);



    // Lanzar hilos
    pthread_t th_scheduler, th_ciclo;

    pthread_create(&th_scheduler, NULL, hilo_scheduler, cpu);
    pthread_create(&th_ciclo,     NULL, hilo_ciclo_cpu, cpu);

    pthread_detach(th_scheduler);
    pthread_join(th_ciclo, NULL);

    log_info(cpu->logger, "CPU finalizada");
    return 0;
}
