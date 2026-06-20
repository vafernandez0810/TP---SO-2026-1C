#ifndef CONTEXTO_H_
#define CONTEXTO_H_

#include <stdint.h>
#include "paquete.h"
#include <commons/collections/list.h>

#define TAMANIO_CONTEXTO_SERIALIZADO 32

typedef struct {
    uint32_t pc;
    uint8_t ax;
    uint8_t bx;
    uint8_t cx;
    uint8_t dx;
    uint32_t eax;
    uint32_t ebx;
    uint32_t ecx;
    uint32_t edx;
    uint32_t si;
    uint32_t di;
} t_contexto;

typedef struct {
    int id_segmento;
    uint32_t base;
    uint32_t limite;
} t_segmento_serializable;

typedef struct {
    t_contexto* contexto;
    int cantidad_segmentos;
    t_segmento_serializable* segmentos;
} t_contexto_ejecucion;

//crea el contexto con todos los registros en 0
t_contexto* crear_contexto(void);

t_buffer* serializar_contexto(t_contexto* contexto, t_list* segmentos); //TODO agregar lista de segmentos

t_contexto_ejecucion* deserializar_contexto(void* stream);//TODO agregar lista de segmentos, tabla en segundo lugar

void liberar_contexto_ejecucion(t_contexto_ejecucion* contexto_ejecucion);

void liberar_buffer_contexto(t_buffer* buffer);


#endif