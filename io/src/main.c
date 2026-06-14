#include "io.h"


int main(int argc, char* argv[]) {
    if (argc != 3) {
        printf("Uso: ./bin/io [archivo_config] [TIPO]\n");
        printf("TIPO puede ser: STDIN | STDOUT | SLEEP\n");
        return EXIT_FAILURE;
    }

    t_io* io = inicializar_io(argc, argv);

    verificar_io(io);

    enviar_conexion(io);

    return 0;
}