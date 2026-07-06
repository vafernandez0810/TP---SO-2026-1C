#include "contexto.h"
#include "paquete.h"
#include <stdlib.h>
#include <string.h>

t_contexto* crear_contexto() {
    t_contexto* contexto = malloc(sizeof(t_contexto));
    if (contexto == NULL) return NULL;

    memset(contexto, 0, sizeof(t_contexto)); 
    return contexto;
}

t_buffer* serializar_contexto(t_contexto* contexto, t_list* segmentos){
    t_buffer* buffer = malloc(sizeof(t_buffer));
    int cantidad_segmentos = list_size(segmentos);
    uint32_t tamanio_segmentos = cantidad_segmentos * (sizeof(int) + sizeof(uint32_t) + sizeof(uint32_t)); //id_segmento + base + limite
    //implementar carga de buffer con los campos del contexto
    //La carga debe ser en el mismo orden que la estructura t_contexto
    //debe respetar el tamanio de cada campo en bytes dentro del buffer
    buffer -> size = TAMANIO_CONTEXTO_SERIALIZADO + sizeof(int) + tamanio_segmentos; 
    buffer -> stream = malloc(buffer -> size);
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
    offset += sizeof(uint32_t);

    memcpy(buffer -> stream + offset, &cantidad_segmentos, sizeof(int));
    offset += sizeof(int);

    for(int i = 0; i < cantidad_segmentos; i++){
        t_segmento_serializable* seg = list_get(segmentos, i);
        memcpy(buffer -> stream + offset, &seg->id_segmento, sizeof(int));
        offset += sizeof(int);
        memcpy(buffer -> stream + offset, &seg->base, sizeof(uint32_t));
        offset += sizeof(uint32_t);
        memcpy(buffer -> stream + offset, &seg->limite, sizeof(uint32_t));
        offset += sizeof(uint32_t);
    }
    
    return buffer;
}
//usar cuando ya usamos el buffer para armar y enviar el paquete
//ej manejar_get_contexto
void liberar_buffer_contexto(t_buffer* buffer){
    free(buffer -> stream);
    free(buffer);
}

t_contexto_ejecucion* deserializar_contexto(void* stream){
    t_contexto_ejecucion* contexto_ejec = malloc(sizeof(t_contexto_ejecucion));
    t_contexto* contexto = malloc(sizeof(t_contexto));
    //implementar carga de contexto con los campos del buffer
    //La carga debe ser en el mismo orden que la estructura t_contexto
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
    offset += sizeof(uint32_t);
    
    int cantidad;

    memcpy(&cantidad, stream + offset, sizeof(int));
    offset += sizeof(int);

    t_segmento_serializable* segmentos = malloc(cantidad * sizeof(t_segmento_serializable));
    for(int i = 0; i < cantidad; i++){
        memcpy(&segmentos[i].id_segmento, stream + offset, sizeof(int));
        offset += sizeof(int);
        memcpy(&segmentos[i].base, stream + offset, sizeof(uint32_t));
        offset += sizeof(uint32_t);
        memcpy(&segmentos[i].limite, stream + offset, sizeof(uint32_t));
        offset += sizeof(uint32_t);
    }

    contexto_ejec->contexto = contexto;
    contexto_ejec->cantidad_segmentos = cantidad;
    contexto_ejec->segmentos = segmentos;

    return contexto_ejec;
}

void liberar_contexto_ejecucion(t_contexto_ejecucion* contexto_ejecucion){
    free(contexto_ejecucion->contexto);
    free(contexto_ejecucion->segmentos);
    free(contexto_ejecucion);
}
