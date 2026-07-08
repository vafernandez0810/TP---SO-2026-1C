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
    int       socket_ks;
    t_list*  procesos;
    t_list*  memory_sticks;
    uint32_t memoria_total;
    t_swap_km* swap;
    bool operacion_exclusiva_en_curso;
    pthread_mutex_t mutex_op_exclusiva;
    pthread_cond_t cond_op_exclusiva;
    pthread_mutex_t mutex_socket_ks;
    pthread_mutex_t mutex_memoria_total;
    pthread_mutex_t mutex_procesos;  
    pthread_mutex_t mutex_memory_sticks;  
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


//inicio y confirmacion
t_kernel_memory* inicializar_kernel_memory(int argc, char* argv[]);
void verificar_kernel_memory(t_kernel_memory* km);

//Atender clientes
void atender_conexiones(t_kernel_memory* km);
void* hilo_atender_cliente(void* arg);

// Handlers para atender distintos modulos(loop recv + procesado). 
void atender_kernel_scheduler(t_kernel_memory* km, int socket_cliente);
void atender_swap(t_kernel_memory* km, int socket_cliente);
void atender_memory_stick(t_kernel_memory* km, int socket_cliente);
void atender_cpu(t_kernel_memory* km, int socket_cliente);

//handlers para KS
void manejar_crear_proceso(t_kernel_memory* km, int socket_cliente, t_list* paquete);
void manejar_finalizar_proceso(t_kernel_memory* km, int socket_cliente, t_list* paquete);
void manejar_free_space_query(t_kernel_memory* km, int socket_cliente, t_list* paquete);
void notificar_memoria_disponible(t_kernel_memory* km);
void notificar_bsod(t_kernel_memory* km);
void manejar_compactacion(t_kernel_memory* km, int socket_cliente);


//handlers para CPU
void manejar_fetch_instruction(t_kernel_memory*km, int socket_cliente, t_list* paquete);
void manejar_get_contexto(t_kernel_memory* km, int socket, t_list* paquete);
void manejar_set_contexto(t_kernel_memory* km, int socket, t_list* paquete);
void manejar_mem_alloc(t_kernel_memory* km, int socket_cliente, t_list* paquete); //crear segmento 
void manejar_mem_free(t_kernel_memory* km, int socket_cliente, t_list* paquete);

//TODO: estos dos son de KS y CPU
void manejar_read_mem(t_kernel_memory* km, int socket_cliente, t_list* paquete);
void manejar_write_mem(t_kernel_memory* km, int socket_cliente, t_list* paquete);

//Memory sticks
//t_memory_stick_km* registrar_memory_stick(t_kernel_memory* km, int socket_cliente, uint32_t tamanio);
void registrar_memory_stick(t_kernel_memory* km, int socket_cliente, uint32_t tamanio);
t_memory_stick_km* buscar_ms(t_kernel_memory* km, uint32_t dir_fisica);
void* leer_de_ms (t_kernel_memory* km, t_memory_stick_km* ms, uint32_t offset_local, uint32_t tamanio);
bool escribir_en_ms (t_kernel_memory* km, t_memory_stick_km* ms, uint32_t direccion_local, void* datos, uint32_t tamanio);
void manejar_desconexion_ms (t_kernel_memory* km, t_memory_stick_km* ms);


//KS


//aux
t_proceso_km* buscar_proceso(t_kernel_memory* km, int pid);
char* leer_archivo(char* path);
t_hueco buscar_hueco(t_kernel_memory* km, uint32_t tamanio);

#endif