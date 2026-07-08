#ifndef SWAP_H_
#define SWAP_H_

#include <unistd.h> 
#include "utils.h"

typedef struct {
    t_log*    logger;         
    t_config* config; 
    char*     log_level;          
    char*     ip_memory;
    char*     puerto_memory;
    char*     swap_file_path; 
    int swap_file_size;
    int block_size;
    FILE* archivo;
} t_swap;

typedef struct {
    int socket;
    t_swap* swap;
} t_atender_cliente_args;

t_swap* inicializar_swap(int argc, char* argv[]);
void verificar_swap(t_swap* swap);
void enviar_conexion(t_swap* swap);

void manejar_read(t_swap* swap, int socket_cliente, t_list* paquete);
void manejar_write(t_swap* swap, int socket_cliente, t_list* paquete);

#endif