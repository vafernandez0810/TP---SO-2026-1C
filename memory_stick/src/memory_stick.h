#ifndef MEMORY_STICK_H_
#define MEMORY_STICK_H_

#include <unistd.h> 
#include "utils.h"  


typedef struct {
    t_log*    logger;         
    t_config* config;             
    char*     log_level;           
    char*     puerto_escucha; 
    char*     ip_kernel_memory;
    char*     puerto_kernel_memory; 
    char*     ip_ms;
    int       socket;
    int       socket_km;  
    int       memory_delay;
    uint32_t  tamanio;
    void*     memory;
} t_memory_stick;

typedef struct {
    int socket;
    t_memory_stick* ms;
} t_atender_cliente_args;

t_memory_stick* inicializar_memory_stick(int argc, char* argv[]);
void verificar_memory_stick (t_memory_stick* ms);
void enviar_conexion(t_memory_stick* ms);
void atender_conexiones(t_memory_stick* ms);
void* hilo_atender_cliente (void* arg);
void atender_cpu(t_memory_stick* ms, int socket_cliente);
void* hilo_atender_km(void* arg);

//manejo de lecturas
void manejar_read(t_memory_stick* ms, int socket_cliente, t_list* paquete);

//manejo de escrituras
void manejar_write(t_memory_stick* ms, int socket_cliente, t_list* paquete);

#endif