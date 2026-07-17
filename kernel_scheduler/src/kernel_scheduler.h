#ifndef KERNEL_SCHEDULER_H_
#define KERNEL_SCHEDULER_H_

#include <unistd.h> 
#include "utils.h"
#include <semaphore.h> 

//***RECURSOS COMPARTIDOS**

extern int pid_contador;
extern pthread_mutex_t mutex_pid_contador;

extern t_list* cola_new;
extern pthread_mutex_t mutex_cola_new;

extern t_list* cola_ready;
extern pthread_mutex_t mutex_cola_ready;

extern sem_t sem_procesos_en_new;

extern pthread_mutex_t mutex_comunicacion_memory;

extern t_list* lista_cpu;
extern pthread_mutex_t mutex_lista_cpu;
extern sem_t sem_cpu_libre;

extern t_list* cola_exit;
extern pthread_mutex_t mutex_cola_exit;

extern sem_t sem_procesos_en_ready;

extern t_list* lista_mutexes;
extern pthread_mutex_t mutex_lista_mutexes;

extern t_list* lista_procesos_global;
extern pthread_mutex_t mutex_lista_procesos_global;

extern t_list* lista_interfaces_io;
extern pthread_mutex_t mutex_lista_interfaces_io;

extern t_list** colas_multinivel; 
extern pthread_mutex_t mutex_colas_multinivel;

// Mailbox para correlacionar request/response en el socket de memoria
extern pthread_mutex_t mutex_respuesta_memoria;
extern pthread_cond_t  cond_respuesta_memoria;
extern t_list*         respuesta_memoria_pendiente;
extern bool            hay_respuesta_memoria;

extern t_list* cola_susp_ready;
extern pthread_mutex_t mutex_cola_susp_ready;

extern pthread_mutex_t mutex_compactacion;
extern pthread_cond_t  cond_compactacion;
extern bool compactacion_en_curso;
extern int  cpus_pendientes_desalojo;


// ***ESTRUCTURAS***
typedef struct {
    t_log*    logger;         
    t_config* config;             
    char*     log_level;           
    char*     puerto_escucha; 
    char*     ip_kernel_memory;
    char*     puerto_kernel_memory; 
    int       socket;
    int       socket_kernel_memory; 
    char*     algoritmo_planificador; 
    int       quantum;
    char**    algoritmos_por_cola;
    int       cantidad_colas;
    bool      queue_preemption;
    int       suspension_timeout;
} t_kernel_scheduler;

typedef struct {
    int socket;
    t_kernel_scheduler* ks;
} t_atender_cliente_args;

typedef struct{
    int id;
    int socket;
    int idCPU;
    int estado;
    char* pid;
} t_io;

typedef enum {
    ESTADO_NEW,
    ESTADO_READY,
    ESTADO_EXEC,
    ESTADO_BLOCK,
    ESTADO_SUSP_READY,
    ESTADO_SUSP_BLOCK,
    ESTADO_EXIT
} t_estado;

typedef struct {
    int pid;        
    t_estado estado;               
    
    // --- Planificación ---
    int prioridad_original; // La prioridad con la que nace
    int prioridad_actual;   
    
    // --- Ejecución ---
    int socket_cpu;                
    
    // --- Instrucciones ---
    char* path_script;
    // --- Bloqueos e IO ---
    char* recurso_esperado; 
    t_paquete* paquete_io;       
    int tiempo_ingreso_block;
    pthread_mutex_t mutex_pcb;   
    uint32_t direccion_logica_io; 
    time_t momento_suspension;
    bool interrupcion_quantum_enviada;
    uint32_t contador_bloqueos;
} t_pcb;

typedef struct {
    //t_pcb* pcb;
    int pid;
    t_kernel_scheduler* ks;
    uint32_t id_bloqueo_asignado;
} t_temporizador_susp_args;

typedef struct {
    char* nombre;
    int pid_duenio;          // -1 si está libre
    t_list* cola_bloqueados; // La sala de espera FIFO
     pthread_mutex_t mutex_interno;
} t_mutex_tp;

typedef struct {
    int id_cpu;             
    int socket;             
    t_pcb* pcb_actual;   
} t_cpu;

typedef struct {
    t_kernel_scheduler* ks;
    t_cpu* cpu_asignada;
    int pid_a_controlar;
} t_args_quantum;

typedef struct {
    char* tipo;               
    int socket_conexion;       
    bool ocupado;               
    t_list* cola_bloqueados;    
    pthread_mutex_t mutex_interfaz;
} t_interfaz_io;

//***FUNCIONES***
t_kernel_scheduler* inicializar_kernel_scheduler(int argc, char* argv[]);
void verificar_kernel_scheduler (t_kernel_scheduler* ks);
void enviar_conexion(t_kernel_scheduler* ks);
void* hilo_crear_conexion(void* arg);
void atender_conexiones(t_kernel_scheduler* ks);
void* hilo_atender_cliente(void* arg);
void atender_io(t_atender_cliente_args* args); 
void atender_cpu(t_atender_cliente_args* args);
t_pcb* crear_pcb(int nuevo_pid, int prioridad_inicial, char* path_script);
void iniciar_hilos_planificadores(t_kernel_scheduler* ks);
t_cpu* registrar_nueva_cpu(int socket, int id);
void* planificador_corto_plazo(void* arg);
void crear_proceso_nuevo(char* path_script, int prioridad, t_kernel_scheduler* ks);
void iniciar_pid0(t_kernel_scheduler* ks, char* path_inicial);
t_pcb* obtener_siguiente_pcb_fifo(t_list* cola_especifica, pthread_mutex_t* mutex_cola);
t_cpu* despachar_pcb_a_cpu(t_pcb* pcb_a_ejecutar, t_kernel_scheduler* ks);
void* hilo_timer_quantum(void* arg);
void iniciar_hilo_quantum(t_pcb* pcb, t_cpu* cpu, t_kernel_scheduler* ks);
t_mutex_tp* buscar_mutex_por_nombre(char* nombre);
t_pcb* buscar_pcb_por_pid(int pid);
void liberar_mutex(char* nombre_mutex, t_pcb* pcb_liberador, t_kernel_scheduler* ks);
void tomar_mutex(char* nombre_mutex, t_pcb* pcb_solicitante, t_kernel_scheduler* ks);
void crear_mutex(char* nombre_mutex, t_kernel_scheduler* ks);
t_interfaz_io* buscar_interfaz_por_nombre(char* nombre);
void solicitar_io(char* nombre_interfaz, t_pcb* pcb_solicitante, t_paquete* parametros, t_kernel_scheduler* ks);
void finalizar_io(t_interfaz_io* io, t_kernel_scheduler* ks);
void inicializar_listas_cmn(t_kernel_scheduler* ks);
t_pcb* obtener_siguiente_pcb_cmn(t_kernel_scheduler* ks, char** algoritmo_salida);
void agregar_a_ready(t_pcb* pcb_nuevo, t_kernel_scheduler* ks);
void enrutar_procesos_hacia_cmn(t_kernel_scheduler* ks);
void aplicar_herencia_prioridad(t_pcb* pcb_dueno, int nueva_prioridad, t_kernel_scheduler* ks);
void* atender_memory(void* arg);
t_list* enviar_y_esperar_respuesta_memoria(t_paquete* paquete, t_kernel_scheduler* ks);
void iniciar_escucha_memoria(t_kernel_scheduler* ks);
void retomar_ejecucion_en_cpu(t_pcb* pcb, t_cpu* cpu, t_kernel_scheduler* ks);
char* pedir_lectura_memoria(int pid, uint32_t direccion_logica, uint32_t tamanio, t_kernel_scheduler* ks);
void pedir_escritura_memoria(int pid, uint32_t direccion_logica, uint32_t tamanio, char* datos, t_kernel_scheduler* ks);
void desalojar_todas_las_cpus(t_kernel_scheduler* ks, char* motivo);
void finalizar_todos_los_procesos(t_kernel_scheduler* ks, char* motivo);
void* temporizador_suspension_block(void* arg);
int comparar_prioridad_desuspension(void* p1, void* p2);
void intentar_desuspender_procesos(t_kernel_scheduler* ks);
void desalojar_todas_las_cpus_menos(t_kernel_scheduler* ks, t_cpu* cpu_excluida, char* motivo);
void ejecutar_compactacion(t_kernel_scheduler* ks, t_pcb* pcb_disparador, int id_segmento, int tamanio, t_cpu* cpu_disparadora);
void* hilo_intentar_desuspender(void* arg);
void destruir_pcb(t_pcb* pcb);
t_cpu* buscar_cpu_por_socket(int socket);
#endif