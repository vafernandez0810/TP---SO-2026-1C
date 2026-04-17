#include "utils.h"
#include <commons/string.h>
#include <commons/config.h>



int main(int argc, char* argv[]) {
    
    t_config* config =  config_create(argv[1]);
    char *logLevel = config_get_string_value(config, "LOG_LEVEL");
 
    char *ipScheduler = config_get_string_value(config, "IP_KERNEL_SCHEDULER");
    char *puertoScheduler = config_get_string_value(config, "PUERTO_KERNEL_SCHEDULER");

    t_log* logger = log_create("io.log", "I/O", true, logLevelFromString(logLevel));
    
    log_info(logger, "IP: %s", ipScheduler);
    log_info(logger, "Puerto: %s", puertoScheduler);


    int socket_scheduler = crear_conexion(ipScheduler, puertoScheduler);


    t_paquete* paquete = crear_paquete(IO_HANDSHAKE);
    enviar_paquete(paquete, socket_scheduler);

    log_info(logger, "Todo ok, por ahora...");


    t_list* respuesta = recibir_paquete(socket_scheduler);
    int codOp = *(int*)list_get(respuesta,0);

    if(codOp == IO_RESPUESTA) { 
        char* msj_recibido = list_get(respuesta, 1);
        log_info(logger, "Respuesta del Kernel: %s", msj_recibido);
    }

    liberar_conexion(socket_scheduler);

    return 0;
}
