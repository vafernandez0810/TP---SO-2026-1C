#include "contexto.h"
#include "paquete.h"
#include <stdlib.h>
#include <string.h>

t_contexto_cpu* crear_contexto_cpu() {
    t_contexto_cpu* contexto = malloc(sizeof(t_contexto_cpu));
    if (contexto == NULL) return NULL;

    memset(contexto, 0, sizeof(t_contexto_cpu)); 
    return contexto;
}

t_buffer* serializar_contexto(t_contexto_cpu* contexto){
    t_buffer* buffer = malloc(sizeof(t_buffer));
    //implementar carga de buffer con los campos del contexto
    //La carga debe ser en el mismo orden que la estructura t_contexto_cpu
    //debe respetar el tamanio de cada campo en bytes dentro del buffer
    buffer -> size = TAMANIO_CONTEXTO_SERIALIZADO;
    buffer -> stream = malloc(TAMANIO_CONTEXTO_SERIALIZADO);
    int offset = 0;
    memcpy(buffer -> stream + offset, &contexto->pc, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(buffer -> stream + offset, &contexto->ax, sizeof(uint8_t));
    offset += sizeof(uint8_t);
    memcpy(buffer -> stream + offset, &contexto->bx, sizeof(uint8_t));
    offset += sizeof(uint8_t);
    memcpy(buffer -> stream + offset, &contexto->cx, sizeof(uint8_t));
    offset += sizeof(uint8_t);
    memcpy(buffer -> stream + offset, &contexto->dx, sizeof(uint8_t));
    offset += sizeof(uint8_t);
    memcpy(buffer -> stream + offset, &contexto->eax, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(buffer -> stream + offset, &contexto->ebx, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(buffer -> stream + offset, &contexto->ecx, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(buffer -> stream + offset, &contexto->edx, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(buffer -> stream + offset, &contexto->si, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(buffer -> stream + offset, &contexto->di, sizeof(uint32_t));
     
    return buffer;
}
//usar cuando ya usamos el buffer para armar y enviar el paquete
//ej manejar_get_contexto
void liberar_buffer_contexto(t_buffer* buffer){
    free(buffer -> stream);
    free(buffer);
}

t_contexto_cpu* deserializar_contexto(void* stream){
    t_contexto_cpu* contexto = malloc(sizeof(t_contexto_cpu));
    //implementar carga de contexto con los campos del buffer
    //La carga debe ser en el mismo orden que la estructura t_contexto_cpu
    //debe respetar el tamanio de cada campo en bytes dentro del buffer
    int offset = 0;
    memcpy(&contexto->pc,  stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(&contexto->ax,  stream + offset, sizeof(uint8_t));
    offset += sizeof(uint8_t);
    memcpy(&contexto->bx,  stream + offset, sizeof(uint8_t));
    offset += sizeof(uint8_t); 
    memcpy(&contexto->cx,  stream + offset, sizeof(uint8_t));
    offset += sizeof(uint8_t);
    memcpy(&contexto->dx,  stream + offset, sizeof(uint8_t));
    offset += sizeof(uint8_t);
    memcpy(&contexto->eax,  stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(&contexto->ebx,  stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(&contexto->ecx,  stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(&contexto->edx,  stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(&contexto->si,  stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(&contexto->di,  stream + offset, sizeof(uint32_t));

    return contexto;
}

