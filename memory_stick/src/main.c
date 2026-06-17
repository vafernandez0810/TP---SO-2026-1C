#include <commons/string.h>
#include <commons/config.h>
#include "memory_stick.h"

int main(int argc, char* argv[]) {
    if (argc != 3) {
        printf("Uso: ./bin/memory_stick [archivo_config] [Tamanio]\n");
        return EXIT_FAILURE;    
    }

    t_memory_stick* ms = inicializar_memory_stick(argc, argv);

    verificar_memory_stick(ms);

    enviar_conexion(ms);

    ms->socket = iniciar_servidor(ms->puerto_escucha);

    atender_conexiones(ms);
   

    return 0;

}
