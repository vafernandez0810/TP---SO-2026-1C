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
    INIT_PROC, // Syscall Iniciar nuevo proceso

    // KERNEL_SHCEDULER -> KERNEL MEMORY
    KS_HANDSHAKE,
    KS_REQUEST,
    KS_CREAR_PROCESO, // Pedido de creacion de Contexto de ejecucion 

    //SWAP -> KERNEL MEMORY
    SWAP_HANDSHAKE,
    SWAP_REQUEST,

    //MS -> KERNEL MEMORY
    MS_REQUEST,
    MS_HANDSHAKE,

    //CPU-> KERNEL MEMORY
    CPU_KM_HANDSHAKE,
    CPU_KM_REQUEST,

    PEDIDO_DESCONEXION,
    CPU_MS_HANDSHAKE,

    // KERNEL MEMORY -> KERNEL SCHEDULER
    KM_CONTEXT_OK
} op_code;

#endif 