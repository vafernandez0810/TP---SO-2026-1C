#ifndef KERNEL_SCHEDULER_H_
#define KERNEL_SCHEDULER_H_

#include <unistd.h> 
#include "utils.h"  


typedef struct {
    t_log*    logger;         
    t_config* config;             
    char*     log_level;           
    char*     puerto_escucha; 
    char*     ip_kernel_memory;
    char*     puerto_kernel_memory; 
    int       socket;  
    char* pid_kernel;
} t_kernel_scheduler;

typedef struct {
    int socket;
    t_kernel_scheduler* ks;
} t_atender_cliente_args;

t_kernel_scheduler* inicializar_kernel_scheduler(int argc, char* argv[]);
void verificar_kernel_scheduler (t_kernel_scheduler* ks);
void enviar_conexion(t_kernel_scheduler* ks);
void* hilo_crear_conexion(void* arg);
void atender_conexiones(t_kernel_scheduler* ks);
void* hilo_atender_cliente(void* arg);
void atender_io(t_atender_cliente_args* args); 
void atender_cpu(t_atender_cliente_args* args);

#endif