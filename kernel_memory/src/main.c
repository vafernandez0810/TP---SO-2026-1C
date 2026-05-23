#include <commons/string.h>
#include <commons/config.h>
#include "kernel_memory.h"



int main(int argc, char* argv[]) {
    
    if (argc != 2) {
        printf("Uso: ./bin/kernel_memory [archivo_config]\n");
        return EXIT_FAILURE;
    }
    
    t_kernel_memory* km = inicializar_kernel_memory(argc, argv);

    verificar_kernel_memory(km);
    
    km->socket = iniciar_servidor(km->puerto_escucha);

    atender_conexiones(km);

    
   

    return 0;
}