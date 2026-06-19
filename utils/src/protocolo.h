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
    CPU_ID,
    SCHEDULER_PID,
    INTERRUPCION,
    INIT_PROC, // Syscall Iniciar nuevo proceso
    EXEC_PROCESS,
    EXIT_PROCESS,
    CPU_BLOQUEADO_IO,
    CPU_FINALIZADO,
    CPU_DESALOJO,
    MOTIVO_IO,
    MOTIVO_EXIT,
    INTERRUPCION_FIN_QUANTUM,
    KM_DESALOJO_QUANTUM,
    CPU_LIBRE,
    
    // KERNEL_SHCEDULER -> KERNEL MEMORY
    KS_HANDSHAKE,
    KS_REQUEST,
    KS_CREAR_PROCESO, // Pedido de creacion de Contexto de ejecucion 
    KM_FREE_SPACE_QUERY,
    KM_RESPONSE_FREE_SPACE,

    //SWAP -> KERNEL MEMORY
    SWAP_HANDSHAKE,
    SWAP_REQUEST,

    //MS -> KERNEL MEMORY
    MS_HANDSHAKE,
    RESPONSE_MS_WRITE_OK,
    RESPONSE_MS_READ,
    MS_SIZE,

    //CPU-> KERNEL MEMORY
    CPU_KM_HANDSHAKE,
    CPU_KM_REQUEST,
    KM_GET_CONTEXTO,
    KM_RESPONSE_CONTEXTO,
    KM_SET_CONTEXTO,
    KM_OK,
    KM_FETCH_INSTRUCTION,
    KM_RESPONSE_INTRUCTION,
    KM_READ_MEM,
    KM_RESPONSE_READ,
    KM_WRITE_MEM,

    PEDIDO_DESCONEXION,
    CPU_MS_HANDSHAKE,

    // KERNEL MEMORY -> KERNEL SCHEDULER
    KM_CONTEXT_OK,
    KM_MEM_DISPO,
    KM_BSOD,

    //MS
    MS_READ,
    MS_WRITE,

    // CPU -> KM: operaciones de memoria de segmentos
    KM_MEM_ALLOC,       // [pid(int), id_segmento(uint32_t), tamanio(uint32_t)]
    KM_MEM_FREE,        // [pid(int), id_segmento(uint32_t)]

    // KM -> KS: compactación
    KM_NEED_COMPACTION, // KM pide a KS desalojar todas las CPUs
    KS_COMPACTION_OK,   // KS confirma que todas las CPUs fueron desalojadas
    KM_COMPACTION_DONE, // KM informa que la compactación terminó

    // KM -> CPU: error de memoria (seg fault, sin espacio)
    KM_MEM_ERROR,

    // KS -> KM: ciclo de vida de procesos
    KS_FINALIZAR_PROCESO,  // [pid(int)] – KS le pide a KM liberar toda la memoria del proceso
} op_code;

#endif 