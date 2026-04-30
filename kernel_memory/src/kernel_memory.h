#ifndef KERNEL_MEMORY_H_
#define KERNEL_MEMORY_H_

#include <unistd.h> 
#include <pthread.h>
#include "utils.h"  


typedef struct {
    t_log*    logger;         
    t_config* config;             
    char*     log_level;           
    char*     puerto_escucha;  
    int       socket;  
} t_kernel_memory;

typedef struct {
    int socket;
    t_kernel_memory* km;
} t_atender_cliente_args;

t_kernel_memory* inicializar_kernel_memory(int argc, char* argv[]);
void verificar_kernel_memory(t_kernel_memory* km);
void atender_conexiones(t_kernel_memory* km);
void* hilo_atender_cliente(void* arg);
/* Handler para sesiones de Kernel Scheduler (loop recv + procesado). */
void atender_kernel_scheduler(t_kernel_memory* km, int socket_cliente);
/* Handler para sesiones de Swap (loop recv + procesado). */
void atender_swap(t_kernel_memory* km, int socket_cliente);
/* Handler para sesiones de Kernel Memory (loop recv + procesado). */
void atender_memory_stick(t_kernel_memory* km, int socket_cliente);
/* Handler para sesiones de CPU (loop recv + procesado). */
void atender_cpu(t_kernel_memory* km, int socket_cliente);

/*
void atender_kernel_scheduler(t_atender_cliente_args* args);
void atender_swap(t_atender_cliente_args* args);
void atender_memory_stick(t_atender_cliente_args* args);
void atender_cpu(t_atender_cliente_args* args);
*/

#endif