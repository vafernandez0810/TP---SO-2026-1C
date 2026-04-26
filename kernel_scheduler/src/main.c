#include <commons/string.h>
#include <commons/config.h>
#include "kernel_scheduler.h"


//Logger iniciado declarado fuera de main y anda papá 

int main(int argc, char* argv[]) {
     
    if (argc != 3) {
        printf("Uso: ./bin/kernel_scheduler [archivo_config] [proceso_inicial] \n");
        return EXIT_FAILURE;
    }

    t_kernel_scheduler* ks = inicializar_kernel_scheduler(argc, argv);

    verificar_kernel_scheduler(ks);

    // Se conecta con Kernel Memory
    enviar_conexion(ks);

    ks->socket = iniciar_servidor(ks->puerto_escucha);

    // Espera que se conecten distintos I/O o CPU
    atender_conexiones(ks);

    return 0;
}