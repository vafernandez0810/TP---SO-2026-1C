#include <commons/string.h>
#include <commons/config.h>
#include "kernel_scheduler.h"


int pid_contador = 0;
pthread_mutex_t pidContador;

t_list* cola_new;
pthread_mutex_t colaNew;

t_list* cola_ready;
pthread_mutex_t colaReady;

sem_t sem_procesos_en_new;
sem_init(sem_procesos_en_new);

pthread_mutex_t comunicacionMemory;


int main(int argc, char* argv[]) {
    
    // Verifica que lo inicien con los valor correspondientes
    if (argc != 3) {
        printf("Uso: ./bin/kernel_scheduler [archivo_config] [proceso_inicial] \n");
        return EXIT_FAILURE;
    }

    // Inicia y verifica el logger
    t_kernel_scheduler* ks = inicializar_kernel_scheduler(argc, argv);
    verificar_kernel_scheduler(ks);

    // Se conecta con Kernel Memory
    enviar_conexion(ks);

    // Inician los planificadores
    iniciar_hilos_planificadores(ks);

    // Recibe conexiones de CPU e IOs
    ks->socket = iniciar_servidor(ks->puerto_escucha);
    atender_conexiones(ks);
    
    return 0;
}