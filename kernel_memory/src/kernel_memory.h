#ifndef KERNEL_MEMORY_H_
#define KERNEL_MEMORY_H_

#include <unistd.h> 
#include "utils.h"  


typedef struct {
    t_log*    logger;         
    t_config* config;             
    char*     log_level;           
    char*     puerto_escucha;  
    int       socket;  
} t_kernel_memory;


t_kernel_memory* inicializar_kernel_memory(int argc, char* argv[]);
void verificar_kernel_memory(t_kernel_memory* km);
void atender_conexiones(t_kernel_memory* km);

#endif