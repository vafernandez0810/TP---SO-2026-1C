#ifndef PROTOCOLO_H_
#define PROTOCOLO_H_

#include <stdint.h>
#include <commons/string.h>

typedef enum
{
    MENSAJE,
    PAQUETE,
    ALGO,
    OTRACOSA
} op_code;

#endif 