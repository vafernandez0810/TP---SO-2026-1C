#include <commons/string.h>
#include <commons/config.h>
#include "kernel_scheduler.h"

sem_t sem_procesos_en_new;
sem_t sem_cpu_libre;
sem_t sem_procesos_en_ready;

int pid_contador = 0;
pthread_mutex_t pidContador;

t_list* cola_new;
pthread_mutex_t colaNew;

t_list* cola_ready;
pthread_mutex_t colaReady;


pthread_mutex_t comunicacionMemory;


t_list* lista_cpu;
pthread_mutex_t mutex_lista_cpu;



int main(int argc, char* argv[]) {

    
sem_init(&sem_procesos_en_ready,0,0);    
sem_init(&sem_cpu_libre,0,0);
sem_init(&sem_procesos_en_new,0,0);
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