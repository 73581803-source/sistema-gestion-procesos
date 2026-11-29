/*
 ============================================================================
  SISTEMA DE GESTION DE PROCESOS
  Asignatura : Estructura de Datos - Universidad Continental
  Compilador : Dev C++ (TDM-GCC)
  Descripcion: Simula la administracion de procesos de un sistema operativo
               usando estructuras de datos dinamicas lineales implementadas
               desde cero (sin <list>, <stack> ni <queue>):
                 1) Lista enlazada simple -> Gestor de procesos
                 2) Cola de prioridad     -> Planificador de CPU
                 3) Pila (LIFO)           -> Gestor de memoria
               Ademas usa un arreglo estatico circular para el historial
               de procesos ejecutados.
 ============================================================================
*/
#include <iostream>
#include <iomanip>
#include <string>
#include <cstdlib>
#include <limits>
#include <cctype>

#ifdef _WIN32
    #ifndef NOMINMAX
        #define NOMINMAX        // evita que windows.h redefina min/max
    #endif
    #include <windows.h>        // SetConsoleTextAttribute (colores)
#endif

using namespace std;ssssssss

/* ------------------------------------------------------------------------
   CONSTANTES GLOBALES
   ------------------------------------------------------------------------ */
const int MEMORIA_TOTAL   = 1024;  // Memoria total simulada (MB)
const int MAX_BLOQUE      = 512;   // Tamano maximo de un bloque (MB)
const int PRIORIDAD_MIN   = 1;     // 1 = prioridad mas alta
const int PRIORIDAD_MAX   = 10;    // 10 = prioridad mas baja
const int MAX_HISTORIAL   = 10;    // Capacidad del arreglo estatico

/* Arreglo estatico con los nombres de los estados posibles de un proceso */
const string NOMBRE_ESTADO[3] = { "LISTO", "EN COLA", "EJECUTADO" };
enum Estado { LISTO = 0, EN_COLA = 1, EJECUTADO = 2 };

/* ========================================================================
   ESTRUCTURAS (NODOS)
   ======================================================================== */

/* Nodo de la LISTA ENLAZADA: guarda los datos de un proceso */
struct Proceso {
    int      id;
    string   nombre;
    int      prioridad;   // 1 (alta) .. 10 (baja)
    int      memoria;     // MB asignados actualmente en la pila
    Estado   estado;
    Proceso* sig;         // enlace al siguiente proceso
};

/* Nodo de la COLA DE PRIORIDAD: apunta a un proceso de la lista */
struct NodoCola {
    Proceso*  proceso;
    NodoCola* sig;
};

/* Nodo de la PILA: representa un bloque de memoria asignado */
struct BloqueMemoria {
    int            idBloque;
    int            idProceso;
    string         nombreProceso;
    int            tamano;    // MB
    BloqueMemoria* sig;       // bloque que esta debajo en la pila
};

/* Registro del historial (se guarda en un ARREGLO ESTATICO) */
struct Ejecucion {
    int    orden;
    int    idProceso;
    string nombre;
    int    prioridad;
};

/* ========================================================================
   VARIABLES GLOBALES (punteros de cabecera de cada estructura)
   ======================================================================== */
Proceso*       cabezaLista  = NULL;   // inicio de la lista enlazada
NodoCola*      frenteCola   = NULL;   // primer elemento de la cola
NodoCola*      finalCola    = NULL;   // ultimo elemento de la cola
BloqueMemoria* topePila     = NULL;   // cima de la pila de memoria

int siguienteIdProceso = 1;           // autoincremento de ID de proceso
int siguienteIdBloque  = 1;           // autoincremento de ID de bloque
int memoriaUsada       = 0;           // MB ocupados en la pila

Ejecucion historial[MAX_HISTORIAL];   // ARREGLO ESTATICO circular
int totalEjecutados = 0;              // contador total de ejecuciones

string to_string_mb(int mb);          // prototipo (definida mas abajo)

/* ========================================================================
   COLORES DE CONSOLA
   Codigos de color de la consola de Windows (0-15). En otros sistemas se
   traducen a secuencias ANSI para que el programa se vea igual.
   ======================================================================== */
enum Color {
    GRIS     = 7,    // texto normal
    AZUL     = 9,    // lineas y bordes
    VERDE    = 10,   // mensajes [OK] y estados correctos
    CIAN     = 11,   // titulos
    ROJO     = 12,   // mensajes [ERROR]
    MAGENTA  = 13,   // datos destacados
    AMARILLO = 14,   // numeros de opcion y [INFO]
    BLANCO   = 15    // texto de las opciones
};

void color(int c) {
    cout.flush();   // escribir lo pendiente con el color anterior
#ifdef _WIN32
    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), c);
#else
    const char* ansi;
    switch (c) {
        case AZUL:     ansi = "\033[1;34m"; break;
        case VERDE:    ansi = "\033[1;32m"; break;
        case CIAN:     ansi = "\033[1;36m"; break;
        case ROJO:     ansi = "\033[1;31m"; break;
        case MAGENTA:  ansi = "\033[1;35m"; break;
        case AMARILLO: ansi = "\033[1;33m"; break;
        case BLANCO:   ansi = "\033[1;37m"; break;
        default:       ansi = "\033[0m";    break;
    }
    cout << ansi;
#endif
}

void normal() { color(GRIS); }

/* Manipuladores: cambian el color y escriben la etiqueta del mensaje.
   El color vuelve a la normalidad en la siguiente pausa o pregunta. */
ostream& msgOK(ostream& o)    { color(VERDE);    return o << "[OK] "; }
ostream& msgERROR(ostream& o) { color(ROJO);     return o << "[ERROR] "; }
ostream& msgINFO(ostream& o)  { color(AMARILLO); return o << "[INFO] "; }

/* Imprime una opcion de menu: numero en amarillo y texto en blanco */
void mostrarOpcion(char num, const string& texto) {
    color(AMARILLO); cout << "   " << num << ". ";
    color(BLANCO);   cout << texto << "\n";
    normal();
}

/* Color segun el estado del proceso */
int colorEstado(int estado) {
    if (estado == 0)      return VERDE;      // LISTO
    else if (estado == 1) return AMARILLO;   // EN COLA
    else                  return MAGENTA;    // EJECUTADO
}

/* ========================================================================
   UTILIDADES DE CONSOLA Y VALIDACION
   ======================================================================== */
void limpiarPantalla() {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

void pausar() {
    color(AZUL);
    cout << "\n  Presione ENTER para continuar...";
    normal();
    cin.ignore(numeric_limits<streamsize>::max(), '\n');
}

void linea(char c = '=', int n = 62) {
    color(AZUL);
    cout << "  " << string(n, c) << "\n";
    normal();
}

void titulo(const string& texto) {
    linea();
    color(CIAN);
    cout << "   " << texto << "\n";
    normal();
    linea();
}

/* Lee un entero en el rango [min, max]. Repite mientras el dato sea invalido */
int leerEntero(const string& mensaje, int min, int max) {
    int valor;
    bool valido = false;
    do {
        normal();
        cout << mensaje;
        cin >> valor;
        if (cin.fail()) {                          // se escribio texto
            cin.clear();
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            cout << "  " << msgERROR << "Debe ingresar un numero entero.\n";
        } else if (valor < min || valor > max) {   // fuera de rango
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            cout << "  " << msgERROR << "El valor debe estar entre " << min
                 << " y " << max << ".\n";
        } else {
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            valido = true;
        }
    } while (!valido);
    return valor;
}

/* Lee un texto no vacio de hasta 'maxLen' caracteres */
string leerTexto(const string& mensaje, int maxLen) {
    string texto;
    while (true) {
        normal();
        cout << mensaje;
        getline(cin, texto);
        // quitar espacios al inicio y al final
        size_t ini = texto.find_first_not_of(" \t");
        size_t fin = texto.find_last_not_of(" \t");
        if (ini == string::npos) {
            cout << "  " << msgERROR << "El nombre no puede estar vacio.\n";
        } else {
            texto = texto.substr(ini, fin - ini + 1);
            if ((int)texto.size() > maxLen)
                cout << "  " << msgERROR << "Maximo " << maxLen << " caracteres.\n";
            else
                return texto;
        }
    }
}

/* Convierte a mayusculas para comparar nombres sin importar mayus/minus */
string aMayusculas(string s) {
    for (size_t i = 0; i < s.size(); i++)
        s[i] = toupper(s[i]);
    return s;
}

/* ========================================================================
   1) LISTA ENLAZADA - GESTOR DE PROCESOS
   ======================================================================== */

/* Busca un proceso por ID. Recorre la lista con WHILE. O(n) */
Proceso* buscarPorId(int id) {
    Proceso* actual = cabezaLista;
    while (actual != NULL) {
        if (actual->id == id)
            return actual;
        actual = actual->sig;
    }
    return NULL;
}

/* Busca un proceso por nombre (sin distinguir mayusculas). O(n) */
Proceso* buscarPorNombre(const string& nombre) {
    string buscado = aMayusculas(nombre);
    Proceso* actual = cabezaLista;
    while (actual != NULL) {
        if (aMayusculas(actual->nombre) == buscado)
            return actual;
        actual = actual->sig;
    }
    return NULL;
}

/* Inserta un nuevo proceso AL FINAL de la lista enlazada */
Proceso* insertarProceso(const string& nombre, int prioridad) {
    Proceso* nuevo   = new Proceso;
    nuevo->id        = siguienteIdProceso++;
    nuevo->nombre    = nombre;
    nuevo->prioridad = prioridad;
    nuevo->memoria   = 0;
    nuevo->estado    = LISTO;
    nuevo->sig       = NULL;

    if (cabezaLista == NULL) {          // lista vacia: el nuevo es la cabeza
        cabezaLista = nuevo;
    } else {                            // avanzar hasta el ultimo nodo
        Proceso* aux = cabezaLista;
        while (aux->sig != NULL)
            aux = aux->sig;
        aux->sig = nuevo;
    }
    return nuevo;
}

/* Elimina un nodo de la lista por su ID. Devuelve true si lo elimino */
bool eliminarDeLista(int id) {
    Proceso* actual   = cabezaLista;
    Proceso* anterior = NULL;
    while (actual != NULL && actual->id != id) {
        anterior = actual;
        actual   = actual->sig;
    }
    if (actual == NULL) return false;          // no existe

    if (anterior == NULL)                      // era la cabeza
        cabezaLista = actual->sig;
    else                                       // estaba en medio o al final
        anterior->sig = actual->sig;

    delete actual;                             // liberar memoria dinamica
    return true;
}

void encabezadoTablaProcesos() {
    color(AMARILLO);
    cout << "  " << left << setw(5) << "ID" << setw(20) << "NOMBRE"
         << setw(11) << "PRIORIDAD" << setw(11) << "MEMORIA" << "ESTADO\n";
    normal();
    linea('-');
}

void filaProceso(const Proceso* p) {
    cout << "  " << left << setw(5) << p->id << setw(20) << p->nombre
         << setw(11) << p->prioridad << setw(11)
         << (p->memoria > 0 ? to_string_mb(p->memoria) : string("-"));
    color(colorEstado(p->estado));
    cout << NOMBRE_ESTADO[p->estado] << "\n";
    normal();
}

/* ========================================================================
   2) COLA DE PRIORIDAD - PLANIFICADOR DE CPU
   ======================================================================== */

/* Encola un proceso en orden de prioridad (1 primero). Si dos procesos
   tienen la misma prioridad se respeta el orden de llegada (FIFO). */
void encolar(Proceso* p) {
    NodoCola* nuevo = new NodoCola;
    nuevo->proceso  = p;
    nuevo->sig      = NULL;

    if (frenteCola == NULL) {                                  // cola vacia
        frenteCola = finalCola = nuevo;
    } else if (p->prioridad < frenteCola->proceso->prioridad) { // va al frente
        nuevo->sig = frenteCola;
        frenteCola = nuevo;
    } else {                                                   // buscar posicion
        NodoCola* aux = frenteCola;
        while (aux->sig != NULL &&
               aux->sig->proceso->prioridad <= p->prioridad)
            aux = aux->sig;
        nuevo->sig = aux->sig;
        aux->sig   = nuevo;
        if (nuevo->sig == NULL) finalCola = nuevo;            // quedo al final
    }
    p->estado = EN_COLA;
}

/* Desencola el proceso del frente (el de mayor prioridad) */
Proceso* desencolar() {
    if (frenteCola == NULL) return NULL;
    NodoCola* aux = frenteCola;
    Proceso*  p   = aux->proceso;
    frenteCola    = frenteCola->sig;
    if (frenteCola == NULL) finalCola = NULL;
    delete aux;
    return p;
}

/* Quita de la cola un proceso especifico (se usa al eliminarlo o al
   cambiar su prioridad). Devuelve true si estaba en la cola. */
bool quitarDeCola(int id) {
    NodoCola* actual   = frenteCola;
    NodoCola* anterior = NULL;
    while (actual != NULL && actual->proceso->id != id) {
        anterior = actual;
        actual   = actual->sig;
    }
    if (actual == NULL) return false;
    if (anterior == NULL) frenteCola = actual->sig;
    else                  anterior->sig = actual->sig;
    if (actual == finalCola) finalCola = anterior;
    delete actual;
    return true;
}

/* Devuelve la posicion (1..n) de un proceso en la cola, o 0 si no esta */
int posicionEnCola(int id) {
    int pos = 1;
    for (NodoCola* aux = frenteCola; aux != NULL; aux = aux->sig, pos++)
        if (aux->proceso->id == id) return pos;
    return 0;
}

int tamanoCola() {
    int n = 0;
    for (NodoCola* aux = frenteCola; aux != NULL; aux = aux->sig) n++;
    return n;
}

/* ========================================================================
   3) PILA - GESTOR DE MEMORIA
   ======================================================================== */

/* PUSH: asigna un bloque de memoria a un proceso (lo coloca en la cima) */
bool push(Proceso* p, int tamano) {
    if (memoriaUsada + tamano > MEMORIA_TOTAL) return false;  // sin espacio
    BloqueMemoria* nuevo  = new BloqueMemoria;
    nuevo->idBloque       = siguienteIdBloque++;
    nuevo->idProceso      = p->id;
    nuevo->nombreProceso  = p->nombre;
    nuevo->tamano         = tamano;
    nuevo->sig            = topePila;   // el nuevo apunta al antiguo tope
    topePila              = nuevo;      // y se convierte en el nuevo tope
    memoriaUsada         += tamano;
    p->memoria           += tamano;
    return true;
}

/* POP: libera el bloque de la cima. Copia sus datos en 'liberado' */
bool pop(BloqueMemoria& liberado) {
    if (topePila == NULL) return false;                       // pila vacia
    BloqueMemoria* aux = topePila;
    liberado = *aux;
    topePila = topePila->sig;
    memoriaUsada -= aux->tamano;
    Proceso* p = buscarPorId(aux->idProceso);
    if (p != NULL) p->memoria -= aux->tamano;
    delete aux;
    return true;
}

int contarBloques() {
    int n = 0;
    BloqueMemoria* aux = topePila;
    while (aux != NULL) { n++; aux = aux->sig; }
    return n;
}

/* ========================================================================
   FUNCION AUXILIAR DE FORMATO
   ======================================================================== */
string to_string_mb(int mb) {
    // Conversion manual de entero a texto (compatible con C++98)
    if (mb == 0) return "0 MB";
    string s = "";
    int n = mb;
    while (n > 0) {
        s = char('0' + n % 10) + s;
        n /= 10;
    }
    return s + " MB";
}

/* ========================================================================
   MODULO 1: MENU DEL GESTOR DE PROCESOS (LISTA ENLAZADA)
   ======================================================================== */
void listarProcesos() {
    titulo("LISTA DE PROCESOS REGISTRADOS (Lista enlazada)");
    if (cabezaLista == NULL) {
        cout << "  La lista esta vacia. No hay procesos registrados.\n";
        return;
    }
    encabezadoTablaProcesos();
    int total = 0;
    Proceso* aux = cabezaLista;
    while (aux != NULL) {
        filaProceso(aux);
        aux = aux->sig;
        total++;
    }
    linea('-');
    cout << "  Total de procesos: " << total << "\n";
}

void opRegistrarProceso() {
    titulo("REGISTRAR NUEVO PROCESO");
    string nombre = leerTexto("  Nombre del proceso: ", 18);
    if (buscarPorNombre(nombre) != NULL) {
        cout << "  " << msgERROR << "Ya existe un proceso llamado \"" << nombre << "\".\n";
        return;
    }
    int prioridad = leerEntero("  Prioridad (1 = alta ... 10 = baja): ",
                               PRIORIDAD_MIN, PRIORIDAD_MAX);
    Proceso* p = insertarProceso(nombre, prioridad);
    cout << "\n  " << msgOK << "Proceso registrado con ID " << p->id << ".\n";
}

void opEliminarProceso() {
    titulo("ELIMINAR PROCESO");
    if (cabezaLista == NULL) { cout << "  No hay procesos registrados.\n"; return; }
    int id = leerEntero("  ID del proceso a eliminar: ", 1, 99999);
    Proceso* p = buscarPorId(id);
    if (p == NULL) {
        cout << "  " << msgERROR << "No existe un proceso con ID " << id << ".\n";
    } else if (p->memoria > 0) {
        cout << "  " << msgERROR << "El proceso tiene " << p->memoria
             << " MB asignados en la pila.\n"
             << "          Libere su memoria antes de eliminarlo.\n";
    } else {
        string nombre = p->nombre;
        if (quitarDeCola(id))
            cout << "  (Se retiro tambien de la cola del planificador)\n";
        eliminarDeLista(id);
        cout << "  " << msgOK << "Proceso \"" << nombre << "\" eliminado.\n";
    }
}

void opBuscarPorId() {
    titulo("BUSCAR PROCESO POR ID");
    int id = leerEntero("  ID a buscar: ", 1, 99999);
    Proceso* p = buscarPorId(id);
    if (p == NULL) {
        cout << "  " << msgINFO << "No se encontro el proceso con ID " << id << ".\n";
    } else {
        encabezadoTablaProcesos();
        filaProceso(p);
    }
}

void opBuscarPorNombre() {
    titulo("BUSCAR PROCESO POR NOMBRE");
    string nombre = leerTexto("  Nombre a buscar: ", 18);
    Proceso* p = buscarPorNombre(nombre);
    if (p == NULL) {
        cout << "  " << msgINFO << "No se encontro el proceso \"" << nombre << "\".\n";
    } else {
        encabezadoTablaProcesos();
        filaProceso(p);
    }
}

void opModificarPrioridad() {
    titulo("MODIFICAR PRIORIDAD DE UN PROCESO");
    int id = leerEntero("  ID del proceso: ", 1, 99999);
    Proceso* p = buscarPorId(id);
    if (p == NULL) {
        cout << "  " << msgERROR << "No existe un proceso con ID " << id << ".\n";
        return;
    }
    if (p->estado == EJECUTADO) {
        cout << "  " << msgERROR << "El proceso ya fue ejecutado.\n";
        return;
    }
    cout << "  Prioridad actual: " << p->prioridad << "\n";
    int nueva = leerEntero("  Nueva prioridad (1-10): ",
                           PRIORIDAD_MIN, PRIORIDAD_MAX);
    p->prioridad = nueva;
    // Si esta en la cola, se reubica segun su nueva prioridad
    if (quitarDeCola(id)) {
        encolar(p);
        cout << "  (Reubicado en la cola: posicion " << posicionEnCola(id) << ")\n";
    }
    cout << "  " << msgOK << "Prioridad actualizada a " << nueva << ".\n";
}

void menuProcesos() {
    int op;
    do {
        limpiarPantalla();
        titulo("GESTOR DE PROCESOS  -  Lista enlazada");
        mostrarOpcion('1', "Registrar proceso (insertar)");
        mostrarOpcion('2', "Eliminar proceso");
        mostrarOpcion('3', "Buscar proceso por ID");
        mostrarOpcion('4', "Buscar proceso por nombre");
        mostrarOpcion('5', "Modificar prioridad");
        mostrarOpcion('6', "Listar todos los procesos");
        mostrarOpcion('0', "Volver al menu principal");
        linea('-');
        op = leerEntero("  Opcion: ", 0, 6);
        if (op != 0) cout << "\n";
        switch (op) {
            case 1: opRegistrarProceso();   break;
            case 2: opEliminarProceso();    break;
            case 3: opBuscarPorId();        break;
            case 4: opBuscarPorNombre();    break;
            case 5: opModificarPrioridad(); break;
            case 6: listarProcesos();       break;
        }
        if (op != 0) pausar();
    } while (op != 0);
}

/* ========================================================================
   MODULO 2: MENU DEL PLANIFICADOR DE CPU (COLA DE PRIORIDAD)
   ======================================================================== */
void verCola() {
    titulo("COLA DE PRIORIDAD DEL PLANIFICADOR");
    if (frenteCola == NULL) {
        cout << "  La cola esta vacia.\n";
        return;
    }
    color(AMARILLO);
    cout << "  " << left << setw(6) << "POS" << setw(5) << "ID"
         << setw(20) << "NOMBRE" << "PRIORIDAD\n";
    normal();
    linea('-');
    int pos = 1;
    for (NodoCola* aux = frenteCola; aux != NULL; aux = aux->sig) {
        cout << "  " << left << setw(6) << pos++ << setw(5) << aux->proceso->id
             << setw(20) << aux->proceso->nombre << aux->proceso->prioridad;
        if (aux == frenteCola) { color(VERDE);   cout << "   <- FRENTE"; }
        if (aux == finalCola)  { color(MAGENTA); cout << "   <- FINAL"; }
        normal();
        cout << "\n";
    }
    linea('-');
    cout << "  Procesos en espera: " << tamanoCola() << "\n";
    // Representacion grafica de la cola
    color(VERDE);
    cout << "\n  FRENTE -> ";
    color(CIAN);
    for (NodoCola* aux = frenteCola; aux != NULL; aux = aux->sig)
        cout << "[ID" << aux->proceso->id << "|P" << aux->proceso->prioridad
             << "] -> ";
    color(MAGENTA);
    cout << "NULL\n";
    normal();
}

void opEncolar() {
    titulo("ENCOLAR PROCESO EN EL PLANIFICADOR");
    int id = leerEntero("  ID del proceso a encolar: ", 1, 99999);
    Proceso* p = buscarPorId(id);
    if (p == NULL)
        cout << "  " << msgERROR << "No existe un proceso con ID " << id << ".\n";
    else if (p->estado == EN_COLA)
        cout << "  " << msgERROR << "El proceso ya esta en la cola (posicion "
             << posicionEnCola(id) << ").\n";
    else if (p->estado == EJECUTADO)
        cout << "  " << msgERROR << "El proceso ya fue ejecutado.\n";
    else {
        encolar(p);
        cout << "  " << msgOK << "\"" << p->nombre << "\" encolado con prioridad "
             << p->prioridad << " -> posicion " << posicionEnCola(id) << ".\n";
    }
}

void opEncolarTodos() {
    titulo("ENCOLAR TODOS LOS PROCESOS LISTOS");
    int cont = 0;
    for (Proceso* p = cabezaLista; p != NULL; p = p->sig) {
        if (p->estado == LISTO) {
            encolar(p);
            cont++;
        }
    }
    if (cont == 0) cout << "  " << msgINFO << "No hay procesos en estado LISTO.\n";
    else           cout << "  " << msgOK << "Se encolaron " << cont << " procesos.\n";
}

/* Guarda la ejecucion en el arreglo estatico circular */
void registrarEnHistorial(Proceso* p) {
    int indice = totalEjecutados % MAX_HISTORIAL;   // posicion circular
    historial[indice].orden     = totalEjecutados + 1;
    historial[indice].idProceso = p->id;
    historial[indice].nombre    = p->nombre;
    historial[indice].prioridad = p->prioridad;
    totalEjecutados++;
}

void opEjecutar() {
    titulo("EJECUTAR SIGUIENTE PROCESO (desencolar)");
    Proceso* p = desencolar();
    if (p == NULL) {
        cout << "  " << msgINFO << "No hay procesos en la cola.\n";
        return;
    }
    cout << "  Ejecutando \"" << p->nombre << "\" (ID " << p->id
         << ", prioridad " << p->prioridad << ")\n  ";
    color(VERDE);
    for (int i = 0; i < 10; i++) cout << "#";       // barra de progreso
    cout << " 100%\n";
    normal();
    p->estado = EJECUTADO;
    registrarEnHistorial(p);
    cout << "  " << msgOK << "Proceso finalizado. Quedan " << tamanoCola()
         << " en la cola.\n";
}

void opVerFrente() {
    titulo("SIGUIENTE PROCESO A EJECUTAR (frente)");
    if (frenteCola == NULL) cout << "  La cola esta vacia.\n";
    else cout << "  ID " << frenteCola->proceso->id << " - "
              << frenteCola->proceso->nombre << " (prioridad "
              << frenteCola->proceso->prioridad << ")\n";
}

void opBuscarEnCola() {
    titulo("BUSCAR PROCESO EN LA COLA");
    int id = leerEntero("  ID a buscar: ", 1, 99999);
    int pos = posicionEnCola(id);
    if (pos == 0) cout << "  " << msgINFO << "El proceso " << id << " no esta en la cola.\n";
    else          cout << "  " << msgOK << "El proceso " << id << " esta en la posicion "
                       << pos << " de " << tamanoCola() << ".\n";
}

void menuPlanificador() {
    int op;
    do {
        limpiarPantalla();
        titulo("PLANIFICADOR DE CPU  -  Cola de prioridad");
        mostrarOpcion('1', "Encolar un proceso");
        mostrarOpcion('2', "Encolar todos los procesos LISTOS");
        mostrarOpcion('3', "Ejecutar siguiente proceso (desencolar)");
        mostrarOpcion('4', "Ver cola actual");
        mostrarOpcion('5', "Ver siguiente proceso (frente)");
        mostrarOpcion('6', "Buscar proceso en la cola");
        mostrarOpcion('0', "Volver al menu principal");
        linea('-');
        op = leerEntero("  Opcion: ", 0, 6);
        if (op != 0) cout << "\n";
        switch (op) {
            case 1: opEncolar();      break;
            case 2: opEncolarTodos(); break;
            case 3: opEjecutar();     break;
            case 4: verCola();        break;
            case 5: opVerFrente();    break;
            case 6: opBuscarEnCola(); break;
        }
        if (op != 0) pausar();
    } while (op != 0);
}

/* ========================================================================
   MODULO 3: MENU DEL GESTOR DE MEMORIA (PILA)
   ======================================================================== */
void estadoMemoria() {
    titulo("ESTADO ACTUAL DE LA MEMORIA (Pila)");
    int libre = MEMORIA_TOTAL - memoriaUsada;
    cout << "  Memoria total : " << MEMORIA_TOTAL << " MB\n"
         << "  Memoria usada : " << memoriaUsada  << " MB\n"
         << "  Memoria libre : " << libre         << " MB\n"
         << "  Bloques       : " << contarBloques() << "\n";
    // Barra de uso: 20 casillas, cada una = 5%
    int llenas = (memoriaUsada * 20) / MEMORIA_TOTAL;
    int porcentaje = (memoriaUsada * 100) / MEMORIA_TOTAL;
    cout << "  Uso           : [";
    if (porcentaje < 60)      color(VERDE);
    else if (porcentaje < 85) color(AMARILLO);
    else                      color(ROJO);
    for (int i = 0; i < 20; i++) cout << (i < llenas ? '#' : '.');
    normal();
    cout << "] " << porcentaje << "%\n\n";

    if (topePila == NULL) {
        cout << "  La pila esta vacia (no hay bloques asignados).\n";
        return;
    }
    cout << "  Contenido de la pila (de la cima hacia la base):\n";
    BloqueMemoria* aux = topePila;
    while (aux != NULL) {
        color(AZUL);
        cout << "     +--------------------------------------+";
        if (aux == topePila) { color(VERDE); cout << "  <- TOPE"; }
        color(AZUL);
        cout << "\n     | ";
        color(BLANCO);
        cout << "Bloque " << left << setw(3) << aux->idBloque
             << " " << setw(16) << aux->nombreProceso
             << right << setw(6) << aux->tamano << " MB ";
        color(AZUL);
        cout << "|\n";
        aux = aux->sig;
    }
    color(AZUL);
    cout << "     +--------------------------------------+";
    color(MAGENTA);
    cout << "  <- BASE\n";
    normal();
}

void opAsignarMemoria() {
    titulo("ASIGNAR MEMORIA (push)");
    int id = leerEntero("  ID del proceso: ", 1, 99999);
    Proceso* p = buscarPorId(id);
    if (p == NULL) {
        cout << "  " << msgERROR << "No existe un proceso con ID " << id << ".\n";
        return;
    }
    if (p->estado == EJECUTADO) {
        cout << "  " << msgERROR << "El proceso ya termino; no requiere memoria.\n";
        return;
    }
    int libre = MEMORIA_TOTAL - memoriaUsada;
    cout << "  Memoria libre: " << libre << " MB\n";
    int tam = leerEntero("  Tamano del bloque en MB (1-512): ", 1, MAX_BLOQUE);
    if (push(p, tam))
        cout << "  " << msgOK << "Bloque " << (siguienteIdBloque - 1) << " de " << tam
             << " MB asignado a \"" << p->nombre << "\".\n";
    else
        cout << "  " << msgERROR << "Memoria insuficiente: se piden " << tam
             << " MB y solo hay " << libre << " MB libres.\n";
}

void opLiberarMemoria() {
    titulo("LIBERAR MEMORIA (pop)");
    BloqueMemoria liberado;
    if (pop(liberado))
        cout << "  " << msgOK << "Se libero el bloque " << liberado.idBloque << " ("
             << liberado.tamano << " MB) del proceso \""
             << liberado.nombreProceso << "\".\n"
             << "  Memoria libre ahora: " << (MEMORIA_TOTAL - memoriaUsada)
             << " MB\n";
    else
        cout << "  " << msgERROR << "Pila vacia: no hay bloques que liberar.\n";
}

void opVerTope() {
    titulo("BLOQUE EN LA CIMA (peek)");
    if (topePila == NULL) cout << "  La pila esta vacia.\n";
    else cout << "  Bloque " << topePila->idBloque << " - proceso \""
              << topePila->nombreProceso << "\" - " << topePila->tamano
              << " MB\n";
}

void opBuscarBloques() {
    titulo("BUSCAR BLOQUES DE UN PROCESO");
    int id = leerEntero("  ID del proceso: ", 1, 99999);
    int cont = 0, suma = 0;
    for (BloqueMemoria* aux = topePila; aux != NULL; aux = aux->sig) {
        if (aux->idProceso == id) {
            cout << "  - Bloque " << aux->idBloque << ": " << aux->tamano
                 << " MB\n";
            cont++;
            suma += aux->tamano;
        }
    }
    if (cont == 0) cout << "  " << msgINFO << "El proceso " << id
                        << " no tiene bloques asignados.\n";
    else           cout << "  Total: " << cont << " bloque(s), " << suma
                        << " MB\n";
}

void menuMemoria() {
    int op;
    do {
        limpiarPantalla();
        titulo("GESTOR DE MEMORIA  -  Pila (LIFO)");
        mostrarOpcion('1', "Asignar memoria a un proceso (push)");
        mostrarOpcion('2', "Liberar ultimo bloque (pop)");
        mostrarOpcion('3', "Ver bloque en la cima (peek)");
        mostrarOpcion('4', "Ver estado de la memoria");
        mostrarOpcion('5', "Buscar bloques de un proceso");
        mostrarOpcion('0', "Volver al menu principal");
        linea('-');
        op = leerEntero("  Opcion: ", 0, 5);
        if (op != 0) cout << "\n";
        switch (op) {
            case 1: opAsignarMemoria(); break;
            case 2: opLiberarMemoria(); break;
            case 3: opVerTope();        break;
            case 4: estadoMemoria();    break;
            case 5: opBuscarBloques();  break;
        }
        if (op != 0) pausar();
    } while (op != 0);
}

/* ========================================================================
   MODULO 4: HISTORIAL (ARREGLO ESTATICO)
   ======================================================================== */
void verHistorial() {
    limpiarPantalla();
    titulo("HISTORIAL DE EJECUCION (Arreglo estatico circular)");
    if (totalEjecutados == 0) {
        cout << "  Aun no se ha ejecutado ningun proceso.\n";
    } else {
        int cantidad = (totalEjecutados < MAX_HISTORIAL) ? totalEjecutados
                                                         : MAX_HISTORIAL;
        int inicio = totalEjecutados - cantidad;   // ejecucion mas antigua
        color(AMARILLO);
        cout << "  " << left << setw(7) << "ORDEN" << setw(5) << "ID"
             << setw(20) << "NOMBRE" << "PRIORIDAD\n";
        normal();
        linea('-');
        for (int i = inicio; i < totalEjecutados; i++) {
            Ejecucion& e = historial[i % MAX_HISTORIAL];
            cout << "  " << left << setw(7) << e.orden << setw(5)
                 << e.idProceso << setw(20) << e.nombre << e.prioridad << "\n";
        }
        linea('-');
        cout << "  Mostrando " << cantidad << " de " << totalEjecutados
             << " ejecuciones (capacidad: " << MAX_HISTORIAL << ").\n";
    }
    pausar();
}

/* ========================================================================
   DATOS DE EJEMPLO (para la demostracion en clase)
   ======================================================================== */
void cargarEjemplos() {
    limpiarPantalla();
    titulo("CARGAR DATOS DE EJEMPLO");
    const int N = 6;
    string nombres[N]  = { "explorer.exe", "chrome.exe", "antivirus",
                           "spotify.exe", "word.exe", "backup_srv" };
    int prioridades[N] = { 2, 5, 1, 8, 4, 9 };
    int agregados = 0;
    for (int i = 0; i < N; i++) {
        if (buscarPorNombre(nombres[i]) == NULL) {
            insertarProceso(nombres[i], prioridades[i]);
            agregados++;
        }
    }
    cout << "  " << msgOK << "Se agregaron " << agregados << " procesos de ejemplo.\n";
    pausar();
}

/* ========================================================================
   LIBERACION DE TODA LA MEMORIA DINAMICA AL SALIR
   ======================================================================== */
void liberarTodo() {
    while (frenteCola != NULL) desencolar();
    BloqueMemoria b;
    while (pop(b)) { }
    while (cabezaLista != NULL) {
        Proceso* aux = cabezaLista;
        cabezaLista  = cabezaLista->sig;
        delete aux;
    }
}

/* ========================================================================
   PROGRAMA PRINCIPAL
   ======================================================================== */
int main() {
    int opcion;
    do {
        limpiarPantalla();
        titulo("SISTEMA DE GESTION DE PROCESOS  -  Estructura de Datos");
        int nProcesos = 0;
        for (Proceso* p = cabezaLista; p != NULL; p = p->sig) nProcesos++;
        color(VERDE);
        cout << "   Procesos: " << nProcesos << "  |  En cola: " << tamanoCola()
             << "  |  Memoria usada: " << memoriaUsada << "/" << MEMORIA_TOTAL
             << " MB\n";
        normal();
        linea('-');
        mostrarOpcion('1', "Gestor de procesos       (Lista enlazada)");
        mostrarOpcion('2', "Planificador de CPU      (Cola de prioridad)");
        mostrarOpcion('3', "Gestor de memoria        (Pila)");
        mostrarOpcion('4', "Historial de ejecucion   (Arreglo estatico)");
        mostrarOpcion('5', "Cargar datos de ejemplo");
        mostrarOpcion('0', "Salir");
        linea('-');
        opcion = leerEntero("  Seleccione una opcion: ", 0, 5);
        switch (opcion) {
            case 1: menuProcesos();     break;
            case 2: menuPlanificador(); break;
            case 3: menuMemoria();      break;
            case 4: verHistorial();     break;
            case 5: cargarEjemplos();   break;
            case 0:
                liberarTodo();
                color(CIAN);
                cout << "\n  Memoria liberada. Hasta pronto!\n";
                normal();
                break;
        }
    } while (opcion != 0);
    return 0;
}
