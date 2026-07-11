#ifndef KERNEL_MEMORY_H_
#define KERNEL_MEMORY_H_

#include <unistd.h> 
#include <pthread.h>
#include "utils.h"
#include "contexto.h" 

typedef struct {
    int socket_swap;
    int swap_file_size;
    int block_size;
    int blocks_count;
    bool* bitmap;
    t_list* bloques_ocupados;
    pthread_mutex_t mutex_swap;
} t_swap_km;

typedef struct {
    t_log*    logger;         
    t_config* config;             
    char*     log_level;           
    char*     puerto_escucha;
    char*     scripts_basepath;
    int       instruccion_delay;  
    int       segment_max_size;
    char*     allocation_strategy;
    int       compaction_delay;
    int       socket;

    //KS    
    int       socket_ks;
    pthread_mutex_t mutex_socket_ks;

    //PROCESOS
    t_list*  procesos;
    pthread_mutex_t mutex_procesos;  

    //MS
    t_list*  memory_sticks;
    pthread_mutex_t mutex_memory_sticks;  
    uint32_t memoria_total;
    pthread_mutex_t mutex_memoria_total;

    //CPU
    t_list* cpus;
    pthread_mutex_t mutex_cpus;

    //SWAP
    t_swap_km* swap;
    
    //Op Exclusiva
    bool operacion_exclusiva_en_curso;
    pthread_mutex_t mutex_op_exclusiva;
    pthread_cond_t cond_op_exclusiva;
    
} t_kernel_memory;

typedef struct {
    int socket;
    t_kernel_memory* km;
} t_atender_cliente_args;

typedef struct {
    int pid;
    char** instrucciones;
    int cantidad_instrucciones;
    t_contexto* contexto;
    t_list* tabla_segmentos;
} t_proceso_km;

typedef struct {
    int id_segmento;
    uint32_t base;
    uint32_t limite;
} t_segmento_km;

typedef struct {
    int socket_ms;
    char* ip;
    char* puerto;
    uint32_t tamanio;
    uint32_t offset_global;
    pthread_mutex_t mutex_ms;
} t_memory_stick_km;

typedef enum {
    HUECO_ENCONTRADO,
    HUECO_REQUIERE_COMPACTACION,
    HUECO_SIN_MEMORIA
} t_resultado_hueco;

typedef struct {
    t_resultado_hueco resultado;
    uint32_t base;
} t_hueco;

typedef struct {
    int id;
    int socket_cpu;
    pthread_mutex_t mutex_cpu;
} t_cpu_km;

typedef struct {
    int nro_bloque;
    int pid;
    int id_segmento;
    uint32_t tamanio_datos;
} t_bloque_swap;

//inicio y confirmacion
t_kernel_memory* inicializar_kernel_memory(int argc, char* argv[]);
void verificar_kernel_memory(t_kernel_memory* km);

//Atender clientes
void atender_conexiones(t_kernel_memory* km);
void* hilo_atender_cliente(void* arg);

// Handlers(loop recv + procesado). 
void atender_kernel_scheduler(t_kernel_memory* km, int socket_cliente);
void atender_swap(t_kernel_memory* km, int socket_cliente);
void atender_memory_stick(t_kernel_memory* km, int socket_cliente);
void atender_cpu(t_kernel_memory* km, int socket_cliente);

//KS
void manejar_crear_proceso(t_kernel_memory* km, int socket_cliente, t_list* paquete);
void manejar_finalizar_proceso(t_kernel_memory* km, int socket_cliente, t_list* paquete);
void manejar_read_mem(t_kernel_memory* km, int socket_cliente, t_list* paquete);
void manejar_write_mem(t_kernel_memory* km, int socket_cliente, t_list* paquete);
void manejar_mem_alloc(t_kernel_memory* km, int socket_cliente, t_list* paquete); //crear segmento 
void manejar_mem_free(t_kernel_memory* km, int socket_cliente, t_list* paquete);
void manejar_compactacion(t_kernel_memory* km, int socket_cliente);
void notificar_memoria_disponible(t_kernel_memory* km);
void notificar_bsod(t_kernel_memory* km);
void manejar_suspender_proceso(t_kernel_memory* km, int socket_cliente, t_list* paquete);
void manejar_desuspender_proceso(t_kernel_memory* km, int socket_cliente, t_list* paquete);

//SWAP
bool mover_seg_a_swap(t_kernel_memory* km, t_proceso_km* proceso, t_segmento_km* seg);
bool escribir_en_swap(t_kernel_memory* km, int indice_bloque, void* datos);
bool mover_seg_desde_swap(t_kernel_memory* km, t_proceso_km* proceso, t_segmento_km* segmento);
void* leer_de_swap (t_kernel_memory* km, int indice_bloque);

//CPU
void manejar_fetch_instruction(t_kernel_memory*km, int socket_cliente, t_list* paquete);
void manejar_get_contexto(t_kernel_memory* km, int socket, t_list* paquete);
void manejar_set_contexto(t_kernel_memory* km, int socket, t_list* paquete);
void notificar_ms_cpu(t_kernel_memory* km, t_cpu_km* cpu, t_memory_stick_km* ms);
void registrar_cpu(t_kernel_memory*km, int socket_cliente, t_list* paquete);
t_cpu_km* buscar_cpu(t_kernel_memory* km, int socket);
void manejar_desconexion_cpu(t_kernel_memory* km, int socket_cliente);

//Memory sticks
void registrar_memory_stick(t_kernel_memory* km, int socket_cliente, uint32_t tamanio, char* ip, char* puerto);
t_memory_stick_km* buscar_ms(t_kernel_memory* km, uint32_t dir_fisica);
void* leer_de_ms (t_kernel_memory* km, t_memory_stick_km* ms, uint32_t offset_local, uint32_t tamanio);
bool escribir_en_ms (t_kernel_memory* km, t_memory_stick_km* ms, uint32_t direccion_local, void* datos, uint32_t tamanio);
void manejar_desconexion_ms (t_kernel_memory* km, t_memory_stick_km* ms);
void notificar_ms_a_todas_cpus(t_kernel_memory* km, t_memory_stick_km* ms);

//aux
t_proceso_km* buscar_proceso(t_kernel_memory* km, int pid);
char* leer_archivo(char* path);
t_hueco buscar_hueco(t_kernel_memory* km, uint32_t tamanio);
void* leer_fisico(t_kernel_memory* km, uint32_t dir_fisica, uint32_t tamanio);
bool escribir_fisico(t_kernel_memory* km, uint32_t dir_fisica, uint32_t tamanio, void* datos);
uint32_t traducir_dir_logica(t_kernel_memory* km, t_proceso_km* proceso, uint32_t dir_logica, uint32_t tamanio);
int calcular_bloques_libres(t_kernel_memory* km);
int calcular_bloques_necesarios_proceso(t_kernel_memory* km, t_proceso_km* proceso);
t_list* obtener_ids_a_restaurar(t_kernel_memory* km, int pid);
void deshacer_reserva (t_proceso_km* proceso, t_list* segs_reservados);
bool comparar_por_nro_bloque(void* a, void* b);
bool verificar_espacio(t_kernel_memory* km, t_proceso_km* proceso, t_list* ids_a_restaurar, t_list* segs_reservados);
uint32_t calcular_tamanio_segmento(t_kernel_memory* km, int pid, int id_segmento);

#endif