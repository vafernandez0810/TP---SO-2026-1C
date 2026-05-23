#include "cpu.h"
#include <pthread.h>

instr_handler tabla[TOTAL_ENUM] = {
    [NOOP] = op_noop,
    [SET] = op_set,
    [SUM] = op_sum,
    [SUB] = up_sub,
    [JNZ] = op_jnz,
    [COPY_MEM] = op_copy_memory,
    [MOV_IN] = op_mov_in,
    [MOV_OUT] = op_mov_out,
    [MUTEX_CREATE] = op_mutex_create,
    [MUTEX_LOCK] = op_mutex_lock,
    [MUTEX_UNLOCK] = op_mutex_unlock,
    [MEM_ALLOC] = op_mem_alloc,
    [MEM_FREE] = op_mem_free,
    [SLEEP] = op_sleep,
    [STDOUT] = op_stdout,
    [STDIN] = op_stdin,
    [INIT_PROC] = op_init_proc,
    [EXIT] = op_exit};
InstOperacion parsear_operacion(char *str)
{
    if (strcmp(str, "NOOP") == 0)
        return NOOP;
    if (strcmp(str, "SET") == 0)
        return SET;
    if (strcmp(str, "SUM") == 0)
        return SUM;
    if (strcmp(str, "SUB") == 0)
        return SUB;
    if (strcmp(str, "JNZ") == 0)
        return JNZ;
    if (strcmp(str, "COPY_MEM") == 0)
        return COPY_MEM;
    if (strcmp(str, "MOV_IN") == 0)
        return MOV_IN;
    if (strcmp(str, "MOV_OUT") == 0)
        return MOV_OUT;
    if (strcmp(str, "MUTEX_CREATE") == 0)
        return MUTEX_CREATE;
    if (strcmp(str, "MUTEX_LOCK") == 0)
        return MUTEX_LOCK;
    if (strcmp(str, "MUTEX_UNLOCK") == 0)
        return MUTEX_UNLOCK;
    if (strcmp(str, "MEM_ALLOC") == 0)
        return MEM_ALLOC;
    if (strcmp(str, "MEM_FREE") == 0)
        return MEM_FREE;
    if (strcmp(str, "SLEEP") == 0)
        return SLEEP;
    if (strcmp(str, "STDOUT") == 0)
        return STDOUT;
    if (strcmp(str, "STDIN") == 0)
        return STDIN;
    if (strcmp(str, "INIT_PROC") == 0)
        return INIT_PROC;
    if (strcmp(str, "EXIT") == 0)
        return EXIT;
    return TOTAL_ENUM; // desconocido
}

t_cpu *inicializarCpu(int argc, char *argv[])
{
    t_cpu *cpu = malloc(sizeof(t_cpu));
    
    cpu->config = config_create(argv[1]);
    cpu->logLevel = config_get_string_value(cpu->config, "LOG_LEVEL");
    cpu->ipScheduler = config_get_string_value(cpu->config, "IP_SCHEDULER");
    cpu->puertoScheduler = config_get_string_value(cpu->config, "PUERTO_SCHEDULER");
    cpu->ipKernelMemory = config_get_string_value(cpu->config, "IP_KERNEL_MEMORY");
    cpu->puertoKernelMemory = config_get_string_value(cpu->config, "PUERTO_KERNEL_MEMORY");
    cpu->ipMemory = config_get_string_value(cpu->config, "IP_MEMORY");
    cpu->puertoMemory = config_get_string_value(cpu->config, "PUERTO_MEMORY");
    cpu->idCpu = strdup(argv[2]);
    sem_init(&cpu->sem_pid_listo,      0, 0);
    sem_init(&cpu->sem_contexto_listo, 0, 0);

    char buffer[50] = "Cpu_";
    strcat(buffer, argv[2]);
    strcat(buffer, "_log.log");
    cpu->logger = log_create(buffer, "[CPU]", 1, logLevelFromString(cpu->logLevel));
    log_debug(cpu->logger, "CPU INICIANDO...");
    return cpu;
}

void verificar_cpu(t_cpu *cpu)
{
    log_info(cpu->logger, "CPU Iniciado Correctamente");
    log_info(cpu->logger, "Nivel de log: %s", cpu->logLevel);
    log_info(cpu->logger, "ipScheduler %s", cpu->ipScheduler);
    log_info(cpu->logger, "puertoScheduler %s", cpu->puertoScheduler);
    log_info(cpu->logger, "ipKernelMemory %s", cpu->ipKernelMemory);
    log_info(cpu->logger, "puertoKernelMemory %s", cpu->puertoKernelMemory);
    log_info(cpu->logger, "ipMemory %s", cpu->ipMemory);
    log_info(cpu->logger, "puertoMemory %s", cpu->puertoMemory);
}

int crearConexion(char *ip, char *puerto, t_log *logger, char *modulo, op_code codOpR)
{
    int socket = crear_conexion(ip, puerto);
    if (socket == -1)
    {

        log_debug(logger, "No se pudo conectar al modulo %s", modulo);
        return -1;
    }
    // envio del HANDSHAKE
    t_paquete *paquete = crear_paquete(codOpR);
    agregar_a_paquete(paquete, paquete, sizeof(int));
    enviar_paquete(paquete, socket);
    // log_info(cpu->logger, "HNDSHAKE enviado");
    eliminar_paquete(paquete);

    return socket;
}

void decode_execute(t_cpu *cpu, Intruction *inst)
{
    instr_handler funcion = tabla[inst->op];
    if (funcion != NULL)
    {
        funcion(cpu, inst);

        log_info(cpu->logger, "## PID: <PID> - Ejecutando: <INSTRUCCION> - <PARAMETROS>", cpu->intruccion->pc);
    }
}
void actualizarContexto(t_cpu *cpu)
{
}
void notifcarInterrupcion(t_cpu *cpu)
{
}
void verificarInterrupciones(t_cpu *cpu)
{
    if (cpu->interrupcion == 0)
        return NULL;

    if (strcmp(cpu->pid_proceso, cpu->pid_interrumpido) != 0)
    {
        cpu->pid_interrumpido = 0;
        return NULL;
    }
    // guardar contexto en memoria
    actualizarContexto(cpu);
    // avisar al scheduler
    notifcarInterrupcion(cpu);
    // limiear estado
    cpu->pid_interrumpido = 0;
}

void *hiloAtenderInstruccion(void *arg)
{
    t_cpu *cpu = (t_cpu *)arg;
     
    while (1)
    {
        sem_wait(&cpu->sem_pid_listo);
        sem_wait(&cpu->sem_contexto_listo);   
        verificarInterrupciones(cpu);
        Intruction inst = fetch(cpu);
        decode_execute(cpu, &inst);
    }

    return NULL;
}

void *hiloAtenderInterrupcion(void *arg)
{
    t_cpu *cpu = (t_cpu *)arg;
    while (1)
    {
        // falta definir como se envian las interrupciones
        t_list *respuesta = recibir_paquete(cpu->socket_scheduler);

        log_info(cpu->logger, "## Interrupción recibida");

        if (respuesta == NULL)
            break;
        int codOp = *(int *)list_get(respuesta, 0);
        // agregar enum de interrupciones
        if (codOp == INTERRUPCION)
        {
            char *pid = *(int *)list_get(respuesta, 1);
            cpu->interrupcion = 1;
            cpu->pid_interrumpido = strdup(pid);
        }
        list_destroy_and_destroy_elements(respuesta, free);
    }
}

Intruction fetch(t_cpu *cpu)
{
    // aca tengo que agregar el enum delc contexto
    log_info(cpu->logger, "Fetch ");

    t_paquete *paquete = crear_paquete(KM_FETCH_INSTRUCTION);
    agregar_a_paquete(paquete, &(cpu->pid_proceso), sizeof(int));
        log_info(cpu->logger, "Fetch: agrego pid al paquete");

    agregar_a_paquete(paquete, &(cpu->intruccion->pc), sizeof(int)); // el PC esta en veremos de como lo mando
        log_info(cpu->logger, "Fetch: agrego pc al paquete");

    enviar_paquete(paquete, cpu->socket_kernel_memory);
    log_info(cpu->logger, "Program counter enviado ");

    t_list *respuesta = recibir_paquete(cpu->socket_kernel_memory);

    Intruction instr;
    int codOp = *(int *)list_get(respuesta, 0);

    switch (codOp)
    {
    case KM_RESPONSE_INTRUCTION:
        char *stream = list_get(respuesta, 1);
        char **splitStrem = string_split(stream, " ");
        log_info(cpu->logger, "## PID: <PID> - %d - Program Counter: %d", stream, cpu->intruccion->pc);

        instr.op = parsear_operacion(splitStrem[0]);
        instr.val1 = strdup(splitStrem[1]);
        instr.val2 = strdup(splitStrem[2]);
        for (int i = 0; splitStrem[i] != NULL; i++)
            free(splitStrem[i]);
        free(splitStrem);

        break;
    default:
            log_info(cpu->logger, "error al recibir la instruccion", codOp);

        break;
    }

    list_destroy_and_destroy_elements(respuesta, free);
    return instr;
}

void iniciarlizarConexionScheduler(t_cpu *cpu)
{
    pthread_t hilo_kernel_scheduler;

    int hkm = pthread_create(&hilo_kernel_scheduler, NULL, hilo_conectar_scheduler, cpu);
    if (hkm != 0)
    {
        log_error(cpu->logger, "Error al crear el Hilo de kernel Memory");
        return NULL;
    }
}

void iniciarlizarConexionesKernelMemory(t_cpu *cpu)
{
    pthread_t hilo_kernel_memory;
    int hkm = pthread_create(&hilo_kernel_memory, NULL, hilo_conectar_Kernel_memory, cpu);
    if (hkm != 0)
    {
        log_error(cpu->logger, "Error al crear el Hilo de kernel Memory");
        return NULL;
    }
}
void iniciarlizarConexionesMemory(t_cpu *cpu)
{
    pthread_t hilo_memory;
    int hkm = pthread_create(&hilo_memory, NULL, hilo_conectar_memory, cpu);
    if (hkm != 0)
    {
        log_error(cpu->logger, "Error al crear el Hilo de kernel Memory");
        return NULL;
    }
}

// ─────────────────────────────────────────────────────────────
// Hilo 1 — Kernel Scheduler
// Handshake: CPU_KS_HANDSHAKE
// Recibe:    CPU_REQUEST (cuando el Scheduler le manda trabajo)
// Termina:   PEDIDO_DESCONEXION
// ─────────────────────────────────────────────────────────────
void *hilo_conectar_scheduler(void *arg)
{
    t_cpu *cpu = (t_cpu *)arg;
    // establecer conexion
    cpu->socket_scheduler = crearConexion(cpu->ipScheduler, cpu->puertoScheduler, cpu->logger, "CPU", CPU_KS_HANDSHAKE);
    if (cpu->socket_scheduler == -1)
    {
        log_error(cpu->logger, "No pude conectarme al Kernel scheduler");
        return NULL;
    }
    log_debug(cpu->logger, "Hilo Kernel Scheduler lanzado");

    t_paquete *paquete = crear_paquete(CPU_REQUEST);

    // Envio del paquete con el dato
    enviar_paquete(paquete, cpu->socket_scheduler);
    eliminar_paquete(paquete);
    log_info(cpu->logger, "HNDSHAKE enviado");
    while (1)
    {

        log_info(cpu->logger, "Hilo_conectar_scheduler Esperando Respuesta...");

        t_list *respuesta = recibir_paquete(cpu->socket_scheduler);

        if (respuesta == NULL)
        {
            log_error(cpu->logger, "Se perdió la conexión con kernel scheduler");
            return NULL;
        }

        int codOp = *(int *)list_get(respuesta, 0);
        switch (codOp)
        {


        case SCHEDULER_PID:
            log_info(cpu->logger, "Recibi un PID");
            // char *pid = list_get(respuesta, 1);
            char * pid = "0";
            log_info(cpu->logger, "PID:%s ", pid);
            cpu->pid_proceso = strdup(pid);
            sem_post(&cpu->sem_pid_listo);
            break;


        case PEDIDO_DESCONEXION:

            log_info(cpu->logger, " me pide desconectarme, un saludo");
            list_destroy_and_destroy_elements(respuesta, free);
            liberar_conexion(cpu->socket_kernel_memory);
            return NULL;

        default:
            log_info(cpu->logger, "A %d no lo conozco, me las tomo", codOp);
            return NULL;
        }

        list_destroy_and_destroy_elements(respuesta, free);
    }
    liberar_conexion(cpu->socket_scheduler);
}

// ─────────────────────────────────────────────────────────────
// Hilo 2 — Kernel Memory
// Handshake: CPU_KM_HANDSHAKE
// Recibe:    CPU_KM_REQUEST (respuestas de memoria)
// Termina:   PEDIDO_DESCONEXION
// ─────────────────────────────────────────────────────────────

void *hilo_conectar_Kernel_memory(void *arg)
{
    t_cpu *cpu = (t_cpu *)arg;

    cpu->socket_kernel_memory = crearConexion(cpu->ipKernelMemory, cpu->puertoKernelMemory, cpu->logger, "Kernel_Memory", CPU_KM_HANDSHAKE);
    if (cpu->socket_kernel_memory == -1)
    {
        log_error(cpu->logger, "No pude conectarme al Kernel memory");
        return NULL;
    }
    log_info(cpu->logger, "Kernel memory Lanzado ");

    int pid = 0;
    t_paquete *paquete = crear_paquete(KM_GET_CONTEXTO);
    // agregar_a_paquete(paquete, cpu->pid_proceso, strlen(cpu->pid_proceso)+1);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    // Envio del paquete con el dato
    enviar_paquete(paquete, cpu->socket_kernel_memory);
    log_info(cpu->logger, "Kernel memory envio un paquete ");

    eliminar_paquete(paquete);

    while (1)
    {
    log_info(cpu->logger, "Esperando Respuesta...");

        t_list *respuesta = recibir_paquete(cpu->socket_kernel_memory);

        if (respuesta == NULL)
        {
            log_error(cpu->logger, "Se perdió la conexión con Kernel Memory");
            return NULL;
        }

        int codOp = *(int *)list_get(respuesta, 0);
        switch (codOp)
        {
        case KM_RESPONSE_CONTEXTO:
            log_info(cpu->logger, "Recibi el contexto de ");
            t_contexto *contextoInicial = deserializar_contexto(list_get(respuesta, 1));
            cpu->intruccion = contextoInicial;
            sem_post(&cpu->sem_contexto_listo);

            log_info(cpu->logger, "Contexto Inicial Cargado ");

            break;

        case PEDIDO_DESCONEXION:

            log_info(cpu->logger, "me pide desconectarme, un saludo");
                list_destroy_and_destroy_elements(respuesta, free);
                liberar_conexion(cpu->socket_kernel_memory);

            return NULL;

        default:
            log_info(cpu->logger, "A %d no lo conozco, me las tomo", codOp);
            return NULL;
        }

        list_destroy_and_destroy_elements(respuesta, free);
    }
    liberar_conexion(cpu->socket_kernel_memory);
}

void *hilo_conectar_memory(void *arg)
{
    t_cpu *cpu = (t_cpu *)arg;

    cpu->socket_memory = crearConexion(cpu->ipMemory, cpu->puertoMemory, cpu->logger, "Memory", CPU_MS_HANDSHAKE);
    if (cpu->socket_memory == -1)
    {
        log_error(cpu->logger, "No pude conectarme al Memory");
        return NULL;
    }
    // t_paquete *paquete = crear_paquete(CPU_KS_HANDSHAKE);

    // // Envio del paquete con el dato
    // enviar_paquete(paquete, cpu->socket_memory);
    // eliminar_paquete(paquete);
    log_info(cpu->logger, "HNDSHAKE enviado");
    while (1)
    {

        log_info(cpu->logger, "Esperando Respuesta...");

        t_list *respuesta = recibir_paquete(cpu->socket_memory);

        if (respuesta == NULL)
        {
            log_error(cpu->logger, "Se perdió la conexión con ");
            return;
        }

        int codOp = *(int *)list_get(respuesta, 0);
        switch (codOp)
        {
        case MS_REQUEST:

            log_info(cpu->logger, "[MS] Respuesta de Memory recibida");
            // TODO: procesar la respuesta
            list_destroy_and_destroy_elements(respuesta, free);
            break;
        case PEDIDO_DESCONEXION:

            log_info(cpu->logger, "me pide desconectarme, un saludo");
            list_destroy_and_destroy_elements(respuesta, free);
                liberar_conexion(cpu->socket_kernel_memory);
            return;

        default:
            log_info(cpu->logger, "A %d no lo conozco, me las tomo", codOp);
            return;
        }

        list_destroy_and_destroy_elements(respuesta, free);
    }
    liberar_conexion(cpu->socket_memory);
}


void atenderScheduler()
{
}
void atenderKernelMemory()
{
}
