#ifndef PROTOCOLO_H_
#define PROTOCOLO_H_

#include <stdint.h>
#include <commons/string.h>

typedef enum
{
     //INSTRUCCIONES
    NOOP,
    SET,
    SUM,
    SUB,
    JNZ,
    COPY_MEM,
    MOV_IN,
    MOV_OUT,
    MUTEX_CREATE,
    MUTEX_LOCK,
    MUTEX_UNLOCK,
    MEM_ALLOC,
    MEM_FREE,
    SLEEP,
    STDOUT,
    STDIN,
    // **** Syscalls **** 
    INIT_PROC, 
    EXIT,
    TOTAL_ENUM,
    
    // I/O -> KERNEL SCHEDULER
    IO_HANDSHAKE,
    IO_REQUEST,
    IO_DONE,
    TIPO_IO,

    // CPU -> KERNEL SCHEDULER
    EXIT_PROCESS,
    // **** Inicialización ****

    CPU_KS_HANDSHAKE,
    CPU_ID,
    SCHEDULER_PID,

    // **** Interrupciones ****

    INTERRUPCION, // Pedido de interrupcion
    CPU_LIBRE,    // Confirmacion de interrupcion

    EXEC_PROCESS, // Envío de PID a ejecutar en cpu

    MOTIVO_IO, // Hay que eliminarla pero cpu la usa 
    MOTIVO_EXIT, // Hay que eliminarla pero cpu la usa
    CPU_BLOQUEADO_IO, // Hay que eliminarla pero cpu la usa
    CPU_DESALOJO, // Hay que eliminarla pero cpu la usa
    
    // KERNEL_SHCEDULER -> KERNEL MEMORY
    KS_HANDSHAKE,
    KS_REQUEST,
    KS_CREAR_PROCESO, 
    KM_FREE_SPACE_QUERY,
    KM_RESPONSE_FREE_SPACE,
    KS_FINALIZAR_PROCESO,
    KS_CPUS_DESALOJADAS,
    KM_LECTURA_DATOS,
    KM_ESCRITURA_DATOS,
    KS_SUSPENDER_PROCESO,
    KS_DESUSPENDER_PROCESO,

    //SWAP -> KERNEL MEMORY
    SWAP_HANDSHAKE,
    SWAP_REQUEST,

    //MS -> KERNEL MEMORY
    MS_HANDSHAKE,
    RESPONSE_MS_WRITE_OK,
    RESPONSE_MS_READ,
    MS_SIZE,
    MS_INFO,
    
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
    KM_ERROR,
    KM_COMPACTAR,   
    KM_SCALL_OK,
    KM_COMPACTACION_OK,
    KM_SEG_FAULT,
    KM_SWAP_SIN_ESPACIO,
    KM_OUT_OF_MEMORY,

    //KM->CPU
    MS_CONECTADO,
    KM_TMS,

    //MS
    MS_READ,
    MS_WRITE,
   

    //SWAP
    SWAP_TAMANIOS,
    SWAP_READ,
    SWAP_WRITE,
    SWAP_RESPONSE_READ,
    SWAP_RESPONSE_WRITE_OK,
    
} op_code;

#endif 