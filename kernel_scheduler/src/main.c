#include <commons/string.h>
#include <commons/config.h>
#include "kernel_scheduler.h"


// SEMAFOROS:
sem_t sem_procesos_en_new;
sem_t sem_cpu_libre;
sem_t sem_procesos_en_ready;

// MUTEX:
pthread_mutex_t mutex_pid_contador;
pthread_mutex_t mutex_lista_cpu;
pthread_mutex_t mutex_cola_new;
pthread_mutex_t mutex_cola_ready;
pthread_mutex_t mutex_cola_exit;
pthread_mutex_t mutex_comunicacion_memory;
pthread_mutex_t mutex_lista_mutexes;
pthread_mutex_t mutex_lista_procesos_global;
pthread_mutex_t mutex_lista_interfaces_io;
pthread_mutex_t mutex_colas_multinivel;
pthread_mutex_t mutex_respuesta_memoria = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t  cond_respuesta_memoria  = PTHREAD_COND_INITIALIZER;
pthread_mutex_t mutex_cola_susp_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_compactacion = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t  cond_compactacion  = PTHREAD_COND_INITIALIZER;

// LISTAS:
t_list*  lista_cpu;
t_list*  cola_new;
t_list*  cola_ready;
t_list*  cola_exit;
t_list*  lista_mutexes;
t_list*  lista_procesos_global;
t_list*  lista_interfaces_io;
t_list** colas_multinivel; 
t_list*  respuesta_memoria_pendiente = NULL;
t_list* cola_susp_ready; 


// CONTADORES:
int pid_contador = -1;
int  cpus_pendientes_desalojo = 0;

//BOOLS
bool compactacion_en_curso = false;
bool hay_respuesta_memoria = false;

int main(int argc, char* argv[]) {
    
    // INICIALIZAR SEMAFOROS:
    sem_init(&sem_procesos_en_ready,0,0);    
    sem_init(&sem_cpu_libre,0,0);
    sem_init(&sem_procesos_en_new,0,0);

    // INICIALIZAR LISTAS:
    lista_cpu             = list_create();
    cola_new              = list_create();
    cola_ready            = list_create();
    cola_exit             = list_create();
    lista_mutexes         = list_create();
    lista_procesos_global = list_create();
    lista_interfaces_io   = list_create();
    cola_susp_ready       = list_create();

    // Verifica que lo inicien con los valor correspondientes
    if (argc != 3) {
        printf("Uso: ./bin/kernel_scheduler [archivo_config] [proceso_inicial] \n");
        return EXIT_FAILURE;
    }

    // Inicia y verifica el logger
    t_kernel_scheduler* ks = inicializar_kernel_scheduler(argc, argv);
    verificar_kernel_scheduler(ks);

    // Inicializa las colas CMN
    inicializar_listas_cmn(ks);

    // Se conecta con Kernel Memory
    enviar_conexion(ks);
    iniciar_escucha_memoria(ks);
    // Inician los planificadores
    iniciar_hilos_planificadores(ks);
    
    // Carga el PID 0
    iniciar_pid0(ks, argv[2]);
    crear_proceso_nuevo(argv[2], 2, ks);
    crear_proceso_nuevo(argv[2], 1, ks);
    crear_proceso_nuevo(argv[2], 1, ks);

    // Recibe conexiones de CPU e IOs
    ks->socket = iniciar_servidor(ks->puerto_escucha);
    atender_conexiones(ks);
    
    return 0;
}