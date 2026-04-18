#ifndef PROTOCOLO_H_
#define PROTOCOLO_H_

#include <stdint.h>
#include <commons/string.h>

typedef enum
{
    IO_HANDSHAKE, // IO conectado a Planificador
    IO_RESPUESTA, 
    PEDIDO_DESCONEXION,
    KS_HANDSHAKE,
    SWAP_HANDSHAKE,
    MS_HANDSHAKE,
    CPU_KM_HANDSHAKE,
    CPU_KS_HANDSHAKE,
    CPU_MS_HANDSHAKE
} op_code;

#endif 