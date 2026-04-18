#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <commons/log.h>
#include <commons/config.h>
#include <commons/string.h>
#include "utils.h"

#define CFG_IP_KERNEL_SCHEDULER     "IP_KERNEL_SCHEDULER"
#define CFG_PUERTO_KERNEL_SCHEDULER "PUERTO_KERNEL_SCHEDULER"
#define CFG_IP_MEMORY_STICK         "IP_MEMORY_STICK"
#define CFG_PUERTO_MEMORY_STICK     "PUERTO_MEMORY_STICK"
#define CFG_IP_CPU                  "IP_CPU"
#define CFG_PUERTO_CPU              "PUERTO_CPU"
#define CFG_IP_SWAP                 "IP_SWAP"
#define CFG_PUERTO_SWAP             "PUERTO_SWAP"
#define CFG_LOG_LEVEL               "LOG_LEVEL"

int main(int argc, char* argv[])
{
    if (argc != 2) {
        fprintf(stderr, "Uso: %s <kernel_memory.config>\n", argv[0]);
        return 1;
    }

    t_config* cfg = config_create(argv[1]);
    if (!cfg) {
        fprintf(stderr, "No se pudo abrir el archivo de configuracion: %s\n", argv[1]);
        return 2;
    }

    const char* log_str = config_has_property(cfg, CFG_LOG_LEVEL)
                          ? config_get_string_value(cfg, CFG_LOG_LEVEL)
                          : "INFO";

    t_log_level nivel;

    if      (!strcasecmp(log_str, "DEBUG")) nivel = LOG_LEVEL_DEBUG;
    else if (!strcasecmp(log_str, "INFO"))  nivel = LOG_LEVEL_INFO;
    else if (!strcasecmp(log_str, "WARN") || !strcasecmp(log_str, "WARNING"))
        nivel = LOG_LEVEL_WARNING;
    else if (!strcasecmp(log_str, "ERROR")) nivel = LOG_LEVEL_ERROR;
    else {
        printf("Nivel de log invalido: %s. Usando INFO\n", log_str);
        nivel = LOG_LEVEL_INFO;
    }

    t_log * logger = log_create("kernel_memory.log", "KERNEL_MEMORY", 1, nivel);

    char* ip_ks   = config_get_string_value(cfg, CFG_IP_KERNEL_SCHEDULER);
    char*   puerto_ks = config_get_string_value(cfg, CFG_PUERTO_KERNEL_SCHEDULER);

    char* ip_ms   = config_get_string_value(cfg, CFG_IP_MEMORY_STICK);
    char*   puerto_ms = config_get_string_value(cfg, CFG_PUERTO_MEMORY_STICK);

    char* ip_cpu  = config_get_string_value(cfg, CFG_IP_CPU);
    char*   puerto_cpu = config_get_string_value(cfg, CFG_PUERTO_CPU);

    char* ip_swap = config_get_string_value(cfg, CFG_IP_SWAP);
    char*   puerto_swap = config_get_string_value(cfg, CFG_PUERTO_SWAP);

    log_info(logger,
        "Configuracion cargada: KS=%s:%s MS=%s:%s CPU=%s:%s SWAP=%s:%s",
        ip_ks, puerto_ks, ip_ms, puerto_ms,
        ip_cpu, puerto_cpu, ip_swap, puerto_swap);

    log_info(logger, "Iniciando servidor para Memory Stick en puerto %s", puerto_ms);
    int socket_server_ms = iniciar_servidor(puerto_ms);

    int socket_cliente_ms = esperar_cliente(socket_server_ms);
    log_info(logger, "Memory Stick conectado (fd=%d)", socket_cliente_ms);
    
    // conexion con la cpu
    
    log_info(logger, "Iniciando servidor para CPU en puerto %s", puerto_cpu);
    int socket_server_CPU = iniciar_servidor(puerto_cpu);

    int socket_cliente_CPU = esperar_cliente(socket_server_CPU);
    log_info(logger, "Memory CPU conectado (fd=%d)", socket_cliente_CPU);
    

    int cod_op = recibir_operacion(socket_cliente_ms);
    
    if (cod_op == PAQUETE)
        recibir_paquete(socket_cliente_ms);


    config_destroy(cfg);
    log_destroy(logger);

    return 0;
}