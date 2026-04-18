#ifndef PROTOCOLO_H_
#define PROTOCOLO_H_

#include <stdint.h>
#include <commons/string.h>

typedef enum
{
    IO_HANDSHAKE, // IO conectado a Planificador
    IO_RESPUESTA, 
    PEDIDO_DESCONEXION
} op_code;

#endif 