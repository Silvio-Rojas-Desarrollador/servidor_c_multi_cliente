#ifndef NETWORK_H
#define NETWORK_H

#include <winsock2.h>
#include "sqlite3.h"
#include "config_server.h"

/* ===============================================================================
 * 1. CÓDIGOS DE OPERACIÓN DEL PROTOCOLO (OPCODES)
 * ===============================================================================
 * Define qué acción está solicitando el cliente remoto.
 */
#define OP_LOGIN             101
#define OP_CREAR_ESTUDIANTE  102
#define OP_LEER_ESTUDIANTES  103
#define OP_EDITAR_ESTUDIANTE 104
#define OP_BORRAR_ESTUDIANTE 105

/* ===============================================================================
 * 2. ESTRUCTURA UNIFICADA DE PAQUETE DE RED
 * ===============================================================================
 * Bloque binario rígido. Toda comunicación entre cliente y servidor usará este 
 * molde exacto, evitando problemas de alineación de memoria en el socket.
 */
#pragma pack(push, 1)
typedef struct {
    int tipo_operacion;
    int estado;
    int id_estudiante;
    int edad;
    int asistencia;
    char usuario[MAX_USUARIO];
    char password[MAX_PASSWORD];
    char nombre_estudiante[MAX_NOMBRE_ALUMNO];
    char curso[30];
    char turno[20];
} PacketRed;
#pragma pack(pop)

/* ===============================================================================
 * 3. ESTRUCTURA PARA PASO DE ARGUMENTOS A HILOS
 * ===============================================================================
 */
typedef struct {
    SOCKET socket_cliente;
} ThreadArgs;

/* ===============================================================================
 * 3. PROTOTIPOS DE LAS FUNCIONES DE RED
 * ===============================================================================
 * Contrato de ejecución del demonio del servidor.
 */

/* * Inicializa la API de Winsock de Windows y monta el socket principal.
 * Retorna ESTADO_EXITO si el hardware de red responde o ESTADO_ERROR en fallo.
 */
int red_inicializar_servidor();

/* * Coloca al servidor en modo de escucha activa (bucle infinito).
 * Acepta las conexiones entrantes y las despacha para su procesamiento.
 */
void red_escuchar_conexiones(sqlite3 *db);

/* * Gestiona de forma aislada la sesión de un cliente conectado.
 * Recibe sus paquetes, valida credenciales y procesa las peticiones SQL.
 */
DWORD WINAPI red_manejar_cliente(LPVOID lpParam);

/* * Apaga los sockets activos y libera los recursos del sistema operativo.
 */
void red_limpiar_sistema();

#endif // NETWORK_H