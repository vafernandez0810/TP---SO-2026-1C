#ifndef PROTOCOLO_H_
#define PROTOCOLO_H_

#include <stdint.h>
#include <commons/string.h>

typedef enum
{
    // I/O -> KERNEL SCHEDULER
    IO_HANDSHAKE,
    IO_REQUEST,

    // CPU -> KERNEL SCHEDULER
    CPU_KS_HANDSHAKE,
    CPU_REQUEST,

    PEDIDO_DESCONEXION,
    KS_HANDSHAKE,
    SWAP_HANDSHAKE,
    MS_HANDSHAKE,
    CPU_KM_HANDSHAKE,
<<<<<<< HEAD
    CPU_MS_HANDSHAKE
=======
    CPU_KS_HANDSHAKE,
    CPU_MS_HANDSHAKE,
    SCHEDULER_PID
>>>>>>> 176a610 (protocolo de conexion con el cpu)
} op_code;

#endif 