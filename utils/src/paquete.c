#include "paquete.h"
#include "protocolo.h"
#include <string.h>   // Para memcpy
#include <sys/socket.h> // Para send
#include <commons/collections/list.h>

// Todo lo relacionado al envío y llegada de paquetes

t_buffer* crear_buffer(void)
{
    t_buffer* buffer = malloc(sizeof(t_buffer));
    
    if (buffer == NULL) {
        return NULL; 
    }

    buffer->size = 0;
    buffer->stream = NULL;

    return buffer;
}

t_paquete* crear_paquete(op_code code)
{
    t_paquete* paquete = malloc(sizeof(t_paquete));
    if (paquete == NULL) return NULL;

    paquete->codigo_operacion = code;
    paquete->buffer = crear_buffer();

    return paquete;
}

void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio)
{
    paquete->buffer->stream = realloc(paquete->buffer->stream, paquete->buffer->size + tamanio + sizeof(int));
    memcpy(paquete->buffer->stream + paquete->buffer->size, &tamanio, sizeof(int));
    memcpy(paquete->buffer->stream + paquete->buffer->size + sizeof(int), valor, tamanio);
    paquete->buffer->size += tamanio + sizeof(int);
}

void* serializar_paquete(t_paquete* paquete, int bytes)
{
	void * magic = malloc(bytes);
	int desplazamiento = 0;

	memcpy(magic + desplazamiento, &(paquete->codigo_operacion), sizeof(int));
	desplazamiento+= sizeof(int);
	memcpy(magic + desplazamiento, &(paquete->buffer->size), sizeof(int));
	desplazamiento+= sizeof(int);
	memcpy(magic + desplazamiento, paquete->buffer->stream, paquete->buffer->size);
	desplazamiento+= paquete->buffer->size;

	return magic;
}

void enviar_paquete(t_paquete* paquete, int socket_cliente)
{
	int bytes = paquete->buffer->size + 2*sizeof(int);
	void* a_enviar = serializar_paquete(paquete, bytes);

	send(socket_cliente, a_enviar, bytes, 0);

	free(a_enviar);
}

void eliminar_paquete(t_paquete* paquete)
{
    if (paquete->buffer != NULL) {
        free(paquete->buffer->stream); 
        free(paquete->buffer);         
    }
    free(paquete);                     
}

void* recibir_buffer(int* size, int socket_cliente)
{
	void * buffer;

	recv(socket_cliente, size, sizeof(int), MSG_WAITALL);
	buffer = malloc(*size);
	recv(socket_cliente, buffer, *size, MSG_WAITALL);

	return buffer;
}

t_list* recibir_paquete(int socket_cliente)
{
    int size;
    int desplazamiento = 0;
    int cod_op;
    t_list* valores = list_create();

    // 1. Recibimos el Código de Operación (los primeros 4 bytes)
    // Usamos MSG_WAITALL para asegurar que leemos el entero completo
    if (recv(socket_cliente, &cod_op, sizeof(int), MSG_WAITALL) <= 0) {
        list_destroy(valores);
        return NULL; // El cliente se desconectó
    }

    // Guardamos el cod_op en la lista como primer elemento (índice 0)
    // IMPORTANTE: Malloc porque después liberaremos la lista con free()
    int* cod_op_ptr = malloc(sizeof(int));
    *cod_op_ptr = cod_op;
    list_add(valores, cod_op_ptr);

    // 2. Recibimos el tamaño total del buffer (los siguientes 4 bytes)
    if (recv(socket_cliente, &size, sizeof(int), MSG_WAITALL) <= 0) {
        list_destroy_and_destroy_elements(valores, free);
        return NULL;
    }

    // 3. Si hay contenido, lo recibimos y procesamos
    if (size > 0) {
        void* buffer = malloc(size);
        if (recv(socket_cliente, buffer, size, MSG_WAITALL) <= 0) {
            free(buffer);
            list_destroy_and_destroy_elements(valores, free);
            return NULL;
        }

        // Desarmamos el buffer en elementos individuales
        while (desplazamiento < size) {
            int tamanio_elemento;
            // Leemos el tamaño del próximo dato
            memcpy(&tamanio_elemento, buffer + desplazamiento, sizeof(int));
            desplazamiento += sizeof(int);

            // Leemos el dato real
            char* valor = malloc(tamanio_elemento);
            memcpy(valor, buffer + desplazamiento, tamanio_elemento);
            desplazamiento += tamanio_elemento;

            // Agregamos a la lista (índices 1 en adelante)
            list_add(valores, valor);
        }
        free(buffer);
    }

    return valores;
}