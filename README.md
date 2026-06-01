# Sistema de Servidor-Cliente Modular (Arquitectura de Red Concurrente)

Este repositorio contiene el plano arquitectónico y la suite de código para un ecosistema de red de nivel industrial, diseñado bajo principios de modularidad estricta (Metodología MIT). El sistema implementa un servidor de alta eficiencia que facilita la conexión de terminales remotas a un motor de persistencia centralizado, conviviendo pacíficamente con herramientas locales independientes de administración de datos.

## 📊 Plano Arquitectónico del Proyecto Global

```text
[DIRECTORIO RAÍZ DEL PROYECTO]
└── servidor_red/
    │
    ├── datos/
    │   ├── usuarios.dat         # Almacén de credenciales (Estructura binaria fija)
    │   └── archivo.db           # Base de datos SQLite (Campos: nombre, edad, curso, turno)
    │
    ├── mi_servidor/             # SISTEMA SERVIDOR (Daemon Multithreaded)
    │   ├── servidor_central.exe # Ejecutable compilado en la raíz de mi_servidor
    │   ├── sqlite3.c            # Motor SQLite (Amalgama)
    │   │
    │   ├── include/             # CONTRATOS E INTERFACES DEL SERVIDOR
    │   │   ├── network.h        # Definición de PacketRed (284 bytes) y ThreadArgs
    │   │   ├── auth.h           # Interfaz de validación de identidad
    │   │   ├── database.h       # Prototipos de persistencia (Thread-Safe)
    │   │   ├── config_server.h  # Macros de red (Puerto 8080) y rutas
    │   │   └── sqlite3.h        # Cabecera del motor SQL
    │   │
    │   └── src/                 # LÓGICA DE NEGOCIO DEL SERVIDOR
    │       ├── servidor_central.c # Entry point: Orquestador Winsock y accept()
    │       ├── network.c        # Dispatcher de Opcodes y Gestión de Hilos (CreateThread)
    │       ├── auth.c           # Lógica de autenticación (Lectura de usuarios.dat)
    │       └── database.c       # CRUD SQL: Consultas parametrizadas y Callbacks
    │
    ├── mi_administrador/        # HERRAMIENTA DE GESTIÓN LOCAL (CRUD)
    │   ├── administrador.exe    # Ejecutable local de administración de consola
    │   ├── sqlite3.dll          # Biblioteca de enlace dinámico para persistencia
    │   │
    │   ├── include/             # CABECERAS DEL ADMINISTRADOR
    │   │   ├── config.h         # Rutas locales a /datos/ y límites de buffer
    │   │   ├── auth_manager.h   # Contrato para gestión de usuarios
    │   │   └── db_manager.h     # Contrato para operaciones ACID sobre archivo.db
    │   │
    │   └── src/                 # IMPLEMENTACIÓN DEL ADMINISTRADOR
    │       ├── central.c        # Orquestador: Interfaz de usuario y menú principal
    │       ├── cargar_tabla.c   # Implementación de INSERCIÓN (Create)
    │       ├── leer_tabla.c     # Implementación de LECTURA (Read) con formateo
    │       ├── auth_manager.c   # Implementación de gestión de usuarios
    │       └── db_manager.c     # Utilidades de conexión y manejo de SQLITE_BUSY
    │
    └── cliente_uno/             # TERMINAL REMOTA DE CONSULTA
        └── main.c               # Cliente autónomo (IP: 192.168.1.1 / Puerto: 8080)