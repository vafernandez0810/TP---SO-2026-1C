#include "utils.h"
#include <commons/string.h>
#include <commons/config.h>
#include "swap.h"


int main(int argc, char* argv[]) {

    t_swap* swap = inicializar_swap(argc, argv);

    verificar_swap(swap);

    enviar_conexion(swap);
    
    return 0;
}