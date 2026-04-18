#ifndef SWAP_H_
#define SWAP_H_

#include <unistd.h> 
#include "utils.h"

typedef struct {
    t_log*    logger;         
    t_config* config; 
    char*     log_level;          
    char*     ip_kernel_memory;
    char*     puerto_kernel_memory; 
} t_swap;


t_swap* inicializar_swap(int argc, char* argv[]);
void verificar_swap(t_swap* swap);
void enviar_conexion(t_swap* swap);
#endif