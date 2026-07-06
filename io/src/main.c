#include "io.h"


int main(int argc, char* argv[]) {
    
    t_io* io = inicializar_io(argc, argv);

    verificar_io(io);

    enviar_conexion(io);

    return 0;
}