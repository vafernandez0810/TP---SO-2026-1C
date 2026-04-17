#ifndef PAQUETE_H_
#define PAQUETE_H_
#include <stdlib.h>
#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>
#include <commons/collections/list.h>
#include <readline/readline.h>
#include "protocolo.h"


typedef struct {
    int     size;   /**< Tamaño del buffer en bytes */
    void*   stream; /**< Puntero al stream de datos */
} t_buffer;

typedef struct {
    op_code     codigo_operacion; /**< Código de operación del paquete */
    t_buffer*   buffer;           /**< Buffer con los datos del paquete */
} t_paquete;



void crear_buffer(t_paquete* paquete);
t_paquete* crear_paquete(int code);
void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio);
void* serializar_paquete(t_paquete* paquete, int bytes);
void enviar_paquete(t_paquete* paquete, int socket_cliente);
void eliminar_paquete(t_paquete* paquete);
void* recibir_buffer(int* size, int socket_cliente);
t_list* recibir_paquete(int socket_cliente);

#endif