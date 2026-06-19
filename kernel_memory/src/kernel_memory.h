#ifndef KERNEL_MEMORY_H_
#define KERNEL_MEMORY_H_

#include <unistd.h> 
#include <pthread.h>
#include <stdbool.h>
#include <string.h>
#include "utils.h"
#include "contexto.h" 

typedef struct {
    uint32_t id;
    uint32_t base;   // dirección física global (suma de todos los MS previos)
    uint32_t limite; // tamaño en bytes
} t_segmento;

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
    t_list*   procesos;
    t_list*   memory_sticks;
    uint32_t  memoria_total;
    pthread_mutex_t mutex_procesos;  
    pthread_mutex_t mutex_memory_sticks;
    pthread_mutex_t mutex_compaction;
    pthread_cond_t  cond_compaction_done;
    bool            compaction_done;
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
    t_list* segmentos;
} t_proceso_km;

typedef struct {
    int socket_ms;
    uint32_t tamanio;
    uint32_t offset_global;
    pthread_mutex_t mutex_ms;
} t_memory_stick_km;

// inicio y confirmacion
t_kernel_memory* inicializar_kernel_memory(int argc, char* argv[]);
void verificar_kernel_memory(t_kernel_memory* km);

// atender clientes
void atender_conexiones(t_kernel_memory* km);
void* hilo_atender_cliente(void* arg);

// handlers de módulos (loop recv + procesado)
void atender_kernel_scheduler(t_kernel_memory* km, int socket_cliente);
void atender_swap(t_kernel_memory* km, int socket_cliente);
void atender_memory_stick(t_kernel_memory* km, int socket_cliente);
void atender_cpu(t_kernel_memory* km, int socket_cliente);

// handlers KS
void manejar_crear_proceso(t_kernel_memory* km, int socket_cliente, t_list* paquete);
void manejar_free_space_query(t_kernel_memory* km, int socket_cliente, t_list* paquete);
void manejar_finalizar_proceso(t_kernel_memory* km, int socket_cliente, t_list* paquete);

// handlers CPU
void manejar_fetch_instruction(t_kernel_memory* km, int socket_cliente, t_list* paquete);
void manejar_get_contexto(t_kernel_memory* km, int socket, t_list* paquete);
void manejar_set_contexto(t_kernel_memory* km, int socket, t_list* paquete);
void manejar_read_mem(t_kernel_memory* km, int socket_cliente, t_list* paquete);
void manejar_write_mem(t_kernel_memory* km, int socket_cliente, t_list* paquete);
void manejar_mem_alloc(t_kernel_memory* km, int socket_cliente, t_list* paquete);
void manejar_mem_free(t_kernel_memory* km, int socket_cliente, t_list* paquete);

// memory sticks
t_memory_stick_km* registrar_memory_stick(t_kernel_memory* km, int socket_cliente, uint32_t tamanio);
void manejar_ms_desconexion(t_kernel_memory* km, t_memory_stick_km* ms_fail);

// segmentación y espacio libre
int32_t encontrar_hueco(t_kernel_memory* km, uint32_t tamanio);
uint32_t calcular_espacio_libre(t_kernel_memory* km);
int64_t traducir_dir_logica(t_kernel_memory* km, int pid, uint32_t dir_logica, uint32_t tamanio);

// compactación
void solicitar_compactacion(t_kernel_memory* km);
void compactar_memoria(t_kernel_memory* km);

// lectura/escritura física en MS
bool leer_bytes_fisico(t_kernel_memory* km, uint32_t dir_fisica, void* buffer, uint32_t tamanio);
bool escribir_bytes_fisico(t_kernel_memory* km, uint32_t dir_fisica, void* buffer, uint32_t tamanio);

// notificaciones al KS
void notificar_ks_mem_dispo(t_kernel_memory* km);
void notificar_ks_bsod(t_kernel_memory* km);

// aux
t_proceso_km* buscar_proceso(t_kernel_memory* km, int pid);
char* leer_archivo(char* path);

#endif