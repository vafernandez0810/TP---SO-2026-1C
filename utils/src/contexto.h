#ifndef CONTEXTO_H_
#define CONTEXTO_H_

#include <stdint.h>
#include "paquete.h"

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
} t_contexto_cpu;

//crea el contexto con todos los registros en 0
t_contexto_cpu* crear_contexto_cpu(void);

t_buffer* serializar_contexto(t_contexto_cpu* contexto);

t_contexto_cpu* deserializar_contexto(void* stream);

void liberar_buffer_contexto(t_buffer* buffer);
#endif