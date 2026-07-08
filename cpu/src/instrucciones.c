#include "cpu.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

uint8_t *getRegistro(t_cpu *cpu, char *nombre)
{
    if (strcmp(nombre, "AX") == 0)
        return &cpu->contexto->ax;
    if (strcmp(nombre, "BX") == 0)
        return &cpu->contexto->bx;
    if (strcmp(nombre, "CX") == 0)
        return &cpu->contexto->cx;
    if (strcmp(nombre, "DX") == 0)
        return &cpu->contexto->dx;
    return NULL;
}

uint32_t *getRegistroExtendido(t_cpu *cpu, char *nombre)
{
    if (strcmp(nombre, "EAX") == 0)
        return &cpu->contexto->eax;
    if (strcmp(nombre, "EBX") == 0)
        return &cpu->contexto->ebx;
    if (strcmp(nombre, "ECX") == 0)
        return &cpu->contexto->ecx;
    if (strcmp(nombre, "EDX") == 0)
        return &cpu->contexto->edx;
    if (strcmp(nombre, "SI") == 0)
        return &cpu->contexto->si;
    if (strcmp(nombre, "DI") == 0)
        return &cpu->contexto->di;
    return NULL;
}

uint32_t leer_registro(t_cpu *cpu, char *nombre)
{
    uint8_t *r8 = getRegistro(cpu, nombre);
    if (r8)
        return (uint32_t)*r8;
    uint32_t *r32 = getRegistroExtendido(cpu, nombre);
    if (r32)
        return (uint32_t)*r32;
    return -1;
}

static bool escribir_registro(t_cpu *cpu, char *nombre, uint32_t valor)
{
    uint8_t *r8 = getRegistro(cpu, nombre);
    if (r8)
    {
        *r8 = (uint8_t)valor;
        return true;
    }

    uint32_t *r32 = getRegistroExtendido(cpu, nombre);
    if (r32)
    {
        *r32 = valor;
        return true;
    }

    log_error(cpu->logger, "[REGISTRO] Nombre inválido: %s", nombre);
    return false;
}

// Instrucciones simples

void op_noop(t_cpu *cpu, Instruccion *inst)
{
    cpu->contexto->pc++;
}

void op_set(t_cpu *cpu, Instruccion *inst)
{
    uint32_t valor = (uint32_t)atoi(inst->val2);
    escribir_registro(cpu, inst->val1, valor);
    cpu->contexto->pc++;
}

void op_sum(t_cpu *cpu, Instruccion *inst)
{
    uint32_t v1 = leer_registro(cpu, inst->val1);
    uint32_t v2 = leer_registro(cpu, inst->val2);
    escribir_registro(cpu, inst->val1, (uint32_t)(v1 + v2));
    cpu->contexto->pc++;
}

void op_sub(t_cpu *cpu, Instruccion *inst)
{
    uint32_t v1 = leer_registro(cpu, inst->val1);
    uint32_t v2 = leer_registro(cpu, inst->val2);
    escribir_registro(cpu, inst->val1, (uint32_t)(v1 - v2));
    cpu->contexto->pc++;
}

void op_jnz(t_cpu *cpu, Instruccion *inst)
{

    uint32_t val = leer_registro(cpu, inst->val1);
    if (val != 0)
        cpu->contexto->pc = (uint32_t)(cpu->contexto->pc + atoi(inst->val2));
    else
        cpu->contexto->pc++;
}
//==================FALTA======================

// COPY_MEM: Deberían traducir ambas direcciones logicas a fisicas (SI y DI) y 
// desde la dirección traducida de SI leen la cantidad de bytes indicadas por el 
// registro y despues lo escriben en la dirección traducida de DI.


void op_copy_memory(t_cpu *cpu, Instruccion *inst)
{   
    cpu->contexto->pc++;
    //obtengo las direcciones
    uint32_t cantBytes = getRegistro(cpu, inst->val1);

    //traduzco ambas direcciones
    uint32_t direFisicaSI = calcularDireccion(cpu->contexto->si, cpu);
    uint32_t direFisicaDI = calcularDireccion(cpu->contexto->di, cpu);
    
    /*==========================
      LEER DESDE MEMORY
    ==========================*/
    // void* buffer = leerEnMemoria(cpu, cpu->socket_memory, MS_READ, direFisicaSI, cantBytes);
    // if(buffer == NULL){
    //     return;
    // }

    t_paquete *p = crear_paquete(MS_READ);
    //direccion
    agregar_a_paquete(p, &direFisicaSI, sizeof(uint32_t) );
    //tamanio
    agregar_a_paquete(p, &cantBytes, sizeof(uint32_t) );
    enviar_paquete(p, cpu->socket_memory);
    eliminar_paquete(p);
    //esperar respuesta
    t_list* respKM = recibir_paquete(cpu->socket_memory);
    uint32_t resp = *(uint32_t*) list_get(respKM,0);
    // uint32_t valor;
    if (resp != RESPONSE_MS_READ) {
        return;
        // valor = *(uint32_t*) list_get(respKM, 1);
    }    

    //copio el valor en el buffer
    void* buffer = malloc(cantBytes);
    memcpy(buffer, list_get(respKM, 1), cantBytes);

    log_info(cpu->logger, "PID: %d - Accion: LEER - Direccion Fisica: %u - Valor: %u", cpu->pid_proceso, direFisicaSI, buffer);
    if (respKM) list_destroy_and_destroy_elements(respKM, free);
    

    /*==========================
      ESCRIBIR EN MEMORY
    ==========================*/
    // escribirMemoria(cpu,cpu->socket_memory, MS_WRITE, direFisicaDI, cantBytes, buffer);
    t_paquete *paquete = crear_paquete(MS_WRITE);
    //direccion
    agregar_a_paquete(paquete, &direFisicaDI, sizeof(uint32_t) );
    //tamanio
    agregar_a_paquete(paquete, &cantBytes, sizeof(uint32_t) );
    //valor
    agregar_a_paquete(paquete, buffer, cantBytes );

    enviar_paquete(paquete, cpu->socket_memory);
    eliminar_paquete(paquete);
    //respueta de confirmacion 
    t_list* respMem = recibir_paquete(cpu->socket_memory);
    uint32_t respMemOP = *(uint32_t*) list_get(respMem,0);
    
    if(validarOperacion(MS_WRITE) == respMemOP){
        log_info(cpu->logger, "PID: %d - Accion: ESCRIBIR - Direccion Fisica: %u - Valor:", cpu->pid_proceso, direFisicaDI);
    }
}
//========================================


void op_mutex_create(t_cpu *cpu, Instruccion *inst)
{
    cpu->contexto->pc++;

    enviar_contexto_a_km(cpu);

    t_paquete *p = crear_paquete(MUTEX_CREATE);
    agregar_a_paquete(p, inst->val1, strlen(inst->val1) + 1);
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    cpu->ejecutando = false;
    log_info(cpu->logger, "## PID: %d - Desalojado por Syscall: MUTEX_CREATE", cpu->pid_proceso);
    cpu->ejecutando = false;
}

void op_mutex_lock(t_cpu *cpu, Instruccion *inst)
{
    cpu->contexto->pc++;

    enviar_contexto_a_km(cpu);

    t_paquete *p = crear_paquete(MUTEX_LOCK);
    agregar_a_paquete(p, inst->val1, strlen(inst->val1) + 1);
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    cpu->ejecutando = false;
}

void op_mutex_unlock(t_cpu *cpu, Instruccion *inst)
{
    cpu->contexto->pc++;

    enviar_contexto_a_km(cpu);
    t_paquete *p = crear_paquete(MUTEX_UNLOCK);
    agregar_a_paquete(p, inst->val1, strlen(inst->val1) + 1);
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);
    cpu->ejecutando = false;
}
// no esta terminado
void op_mov_in(t_cpu *cpu, Instruccion *inst)
{

    // Lectura del prarametro
    //  uint32_t * regDestino =  leer_registro(cpu, inst->val1);
    // Tomar la Dirección Lógica
    uint8_t regOrigen = cpu->contexto->si;

    // Traducirla a Dirección Física
    uint32_t direFisica = calcularDireccion(regOrigen, cpu);
    if (direFisica == -1) {
        // Por ahora solo logueamos el error y avanzamos.
        // El manejo real de SEG_FAULT (avisar al Scheduler para
        // finalizar el proceso) todavía no está implementado.
        cpu->contexto->pc++;
        return;
    }    
    cpu->contexto->pc++;


    // Pedirle a kernel Memory el valor corresponidente a esa direccion y escribo el registro
    // uint32_t valor = pedirValorAMemory(cpu, direFisica, obtener_tamanio_registro(cpu, inst->val1));
    void * valor = leerEnMemoria(cpu,cpu->socket_memory, MS_READ, direFisica, obtener_tamanio_registro(cpu, inst->val1));
    if (valor == NULL ){
        log_error(cpu->logger, "PID: %d - Accion: LEER - Direccion Fisica: %u - Valor: %d", cpu->pid_proceso, direFisica, *(uint32_t *)valor);
        return; // agregar algun error 
    }
    uint32_t dato = *(uint32_t *) valor;

    escribir_registro(cpu, inst->val1, dato);
    log_info(cpu->logger, "PID: %d - Accion: LEER - Direccion Fisica: %u - Valor: %d", cpu->pid_proceso, direFisica, dato);
}

void op_mov_out(t_cpu *cpu, Instruccion *inst)
{

    uint32_t regOrigen = leer_registro(cpu, inst->val1);
    uint32_t direccionLogica = leer_registro(cpu, "DI");
    log_debug(cpu->logger, "regOrigen: %d, direccionLogica:%d", regOrigen, direccionLogica);

    // llamar al traductor de direcciones

    uint32_t direFisica = calcularDireccion(direccionLogica, cpu);
    if (direFisica == -1) {
        // Por ahora solo logueamos el error y avanzamos.
        // El manejo real de SEG_FAULT (avisar al Scheduler para
        // finalizar el proceso) todavía no está implementado.
        cpu->contexto->pc++;
        return;
    }    
    cpu->contexto->pc++;

    // obtengo el tamanio
    uint32_t tamanio = obtener_tamanio_registro(cpu, inst->val1); // verificar si el tamaño debe ser siempre uint32
    
    escribirMemoria( cpu,cpu->socket_memory, MS_WRITE, direFisica,  tamanio, &regOrigen );



    // // pido que se escriba en la memoria
    // t_paquete *paquete = crear_paquete(MS_WRITE);
    // // agregar_a_paquete(paquete, &cpu->pid_proceso, sizeof(int));
    // agregar_a_paquete(paquete, &direFisica, sizeof(uint32_t)); // hay que ver que valores me pide que le pase
    // agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t));    // hay que ver que valores me pide que le pase
    // agregar_a_paquete(paquete, &regOrigen, tamanio);    // hay que ver que valores me pide que le pase
    // enviar_paquete(paquete, cpu->socket_memory);
    // eliminar_paquete(paquete);
    // t_list* resp = recibir_paquete(cpu->socket_memory);
    // if (resp) list_destroy_and_destroy_elements(resp, free);



     log_info(cpu->logger, "PID: %d - Accion: ESCRIBIR - Direccion Fisica: %u - Valor: %u",cpu->pid_proceso, direFisica, regOrigen);

}


void op_mem_alloc(t_cpu *cpu, Instruccion *instruccion)
{
    uint32_t id_segmento = atoi( instruccion->val1);
    uint32_t tamanio = atoi( instruccion->val2);

    log_info(cpu->logger, "[MEM_ALLOC] PID=%d id_seg=%d tamanio=%d", cpu->pid_proceso, id_segmento, tamanio);
    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);

    t_paquete *paquete = crear_paquete(MEM_ALLOC);
    agregar_a_paquete(paquete, &id_segmento, sizeof(uint32_t));
    agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t));
    enviar_paquete(paquete, cpu->socket_scheduler);
    eliminar_paquete(paquete);


    cpu->ejecutando = false;
}

void op_mem_free(t_cpu *cpu, Instruccion *instruccion)
{

    cpu->contexto->pc++;
    uint32_t id_segmento = atoi(instruccion->val1);

    log_info(cpu->logger, "[MEM_FREE] PID=%d id_seg=%u", cpu->pid_proceso, id_segmento);

    enviar_contexto_a_km(cpu);


    t_paquete *paquete = crear_paquete(MEM_FREE);
    agregar_a_paquete(paquete, &id_segmento, sizeof(uint32_t));
    enviar_paquete(paquete, cpu->socket_scheduler);
    eliminar_paquete(paquete);

    cpu->ejecutando = false;
}

// Syscalls — guardan contexto y desalojan

void op_sleep(t_cpu *cpu, Instruccion *inst)
{
    uint32_t tiempo = leer_registro(cpu, inst->val1);
    if (tiempo < 0)
        tiempo = atoi(inst->val1);

    log_info(cpu->logger, "## PID: %d - SLEEP %ld", cpu->pid_proceso, tiempo);

    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);

    // Notificar al Scheduler: bloqueado por IO con el tiempo
    t_paquete *p = crear_paquete(CPU_BLOQUEADO_IO);
    agregar_a_paquete(p, &cpu->pid_proceso, sizeof(int));
    int motivo = MOTIVO_IO;
    agregar_a_paquete(p, &motivo, sizeof(int));
    uint32_t t32 = (uint32_t)tiempo;
    agregar_a_paquete(p, &t32, sizeof(uint32_t));
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    cpu->ejecutando = false;
}

void op_stdin(t_cpu *cpu, Instruccion *inst)
{
    uint32_t val1 = leer_registro(cpu, inst->val1);
    uint32_t val2 = leer_registro(cpu, inst->val2);

    t_paquete *p = crear_paquete(STDIN);
    agregar_a_paquete(p, inst->val1,strlen(inst->val1) + 1); // todavia no estoy seguro de que dobo mandar al scheduler 
    agregar_a_paquete(p, &val2,obtener_tamanio_registro(cpu,inst->val2)); 
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);
    log_info(cpu->logger, "## PID: %d - STDIN %s %s", cpu->pid_proceso, inst->val1, inst->val2);
    cpu->ejecutando = false;
    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);
    notificar_desalojo(cpu, MOTIVO_IO);
}

void op_stdout(t_cpu *cpu, Instruccion *inst)
{
    

    uint32_t val = leer_registro(cpu, inst->val1);
    uint32_t val2 = leer_registro(cpu, inst->val2);

    t_paquete *p = crear_paquete(STDOUT);
    agregar_a_paquete(p, inst->val1,strlen(inst->val1) + 1); // todavia no estoy seguro de que dobo mandar al scheduler 
    agregar_a_paquete(p, &val2,obtener_tamanio_registro(cpu,inst->val2)); 

    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);
    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);
    notificar_desalojo(cpu, MOTIVO_IO);
    log_info(cpu->logger, "## PID: %d - STDOUT: %d", cpu->pid_proceso, val);
}


void op_init_proc(t_cpu *cpu, Instruccion *inst)
{
    cpu->contexto->pc++;
    char *nombre = inst->val1;
    int prioridad = atoi(inst->val2);
    t_paquete *paquete = crear_paquete(INIT_PROC);
    agregar_a_paquete(paquete, nombre, strlen(nombre) + 1);
    agregar_a_paquete(paquete, &prioridad, sizeof(int));
    enviar_paquete(paquete, cpu->socket_scheduler);
    enviar_contexto_a_km(cpu);
    cpu->ejecutando = false;
}
void op_exit(t_cpu *cpu, Instruccion *inst)
{
    log_info(cpu->logger, "## PID: %d - EXIT", cpu->pid_proceso);
    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);
    notificar_desalojo(cpu, EXIT_PROCESS);
    cpu->ejecutando = false;
}
