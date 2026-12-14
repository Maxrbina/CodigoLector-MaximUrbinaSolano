#include <stdio.h>
#include <stdlib.h>   // getenv
#include <string.h>
#include <ctype.h>

/*
 * Nombre del archivo a revisar, dentro de la carpeta HOME.
 * Si tu carpeta esta en ingles, cambia "Descargas" por "Downloads".
 */
#define ARCHIVO "Descargas/ejemplo.txt"


// Contadores del resumen final: lineas correctas, errores y avisos.
int total_ok = 0, total_error = 0, total_aviso = 0;

/*
 * Pila de llaves abiertas.
 *   pila[k]  = numero de la linea donde se abrio la llave '{' numero k.
 *   nllaves  = cuantas llaves siguen abiertas en este momento.
 * Al cerrar una llave '}' se baja nllaves en 1. Si al final nllaves
 * no es 0, quedaron llaves sin cerrar y se sabe en que linea se abrieron.
 */
int pila[100];
int nllaves = 0;

/*
 * Simbolos de la linea que se esta revisando (se reinician en cada linea):
 *   abre     = cuantos '(' tiene
 *   cierra   = cuantos ')' tiene
 *   comillas = cuantas comillas dobles tiene
 */
int abre = 0, cierra = 0, comillas = 0;

/*
 * Copia de la linea que se esta revisando. Sirve para mostrarla debajo
 * del mensaje cuando hay un error o un aviso.
 */
char actual[256];

/*
 * Vale 1 mientras el programa esta dentro de un comentario de bloque
 * (el que empieza con barra-asterisco y termina con asterisco-barra) que
 * ocupa varias lineas. Vale 0 en cualquier otro caso.
 */
int en_comentario = 0;

// Vale 1 si se encontro la funcion main en el codigo revisado.
int hay_main = 0;

/*
 * Funciones que el programa conoce. Si el codigo revisado llama a una
 * que no esta aqui (por ejemplo "print" en vez de "printf"), da error.
 * Si usas una funcion tuya, agregala a esta lista. Termina en NULL.
 */
char *conocidas[] = {"printf", "scanf", "puts", "gets", "fgets", "getchar", "putchar",
                     "strlen", "strcpy", "strcmp", "strcat", "fopen", "fclose",
                     "malloc", "free", "exit", "rand", "srand", "abs", "sqrt", "pow", NULL};

/*
 * Tipos de dato que reconoce al revisar declaraciones (int a = 5;).
 * Termina en NULL.
 */
char *tipos[] = {"int", "float", "double", "char", "long", "short", "unsigned",
                 "signed", "void", "FILE", "size_t", NULL};

/*
 * Palabras propias del lenguaje C. No son variables, asi que no se
 * avisa de ellas como "variable no declarada". Termina en NULL.
 */
char *reservadas[] = {"if", "else", "while", "for", "do", "switch", "case", "default", "break",
                      "continue", "return", "sizeof", "struct", "enum", "union", "typedef",
                      "const", "static", "NULL", "EOF", "stdin", "stdout", "stderr", NULL};

/*
 * Lista de nombres declarados en el codigo revisado (variables, funciones
 * y constantes de #define). Cada nombre mide maximo 49 letras.
 *   vars[k] = el nombre numero k
 *   nvars   = cuantos nombres hay guardados
 */
char vars[200][50];
int nvars = 0;


// Prototipo: revisar_control() llama a revisar_linea(), que se define mas abajo. 
void revisar_linea(char *l, int num);



/*
 * empieza
 *   ENTRA: l = una linea, palabra = la palabra que se busca al inicio
 *   HACE:  compara el inicio de la linea con la palabra y comprueba que
 *          la palabra termine ahi: "if" se reconoce en "if (x)" pero
 *          no en "iface".
 *   SALE:  1 si la linea empieza con esa palabra completa, 0 si no.
 */
int empieza(char *l, char *palabra) {
    int n = strlen(palabra);
    return strncmp(l, palabra, n) == 0 && !(isalnum(l[n]) || l[n] == '_');
}

/*
 * fin_caracter
 *   ENTRA: l = la linea, i = posicion de una comilla simple (')
 *   HACE:  avanza hasta la comilla simple que cierra el caracter
 *          (entiende '\n' y '\'' saltando la letra despues de la barra).
 *   SALE:  la posicion de la comilla que cierra, o la del final de la linea.
 */
int fin_caracter(char *l, int i) {
    i++;
    while (l[i] != '\0' && l[i] != '\'') {
        if (l[i] == '\\' && l[i + 1] != '\0') i++;   // saltar la letra despues de la barra
        i++;
    }
    return i;
}

/*
 * fin_texto
 *   ENTRA: l = la linea, i = posicion de una comilla doble (")
 *   HACE:  avanza hasta la comilla doble que cierra el texto, saltando
 *          las comillas escapadas (por ejemplo \" dentro del texto).
 *   SALE:  la posicion de la comilla que cierra, o la del final de la linea.
 */
int fin_texto(char *l, int i) {
    i++;
    while (l[i] != '\0' && l[i] != '"') {
        if (l[i] == '\\' && l[i + 1] != '\0') i++;
        i++;
    }
    return i;
}

/*
 * fin_comentario
 *   ENTRA: l = la linea, i = posicion desde donde buscar
 *   HACE:  busca donde termina un comentario de bloque (asterisco seguido
 *          de barra). Si lo encuentra, pone en_comentario = 0.
 *   SALE:  la posicion de la barra final, o la del final de la linea si
 *          el comentario sigue abierto en la siguiente linea.
 */
int fin_comentario(char *l, int i) {
    while (l[i] != '\0') {
        if (l[i] == '*' && l[i + 1] == '/') {
            en_comentario = 0;
            return i + 1;
        }
        i++;
    }
    return i;
}

/*
 * quitar_espacios
 *   ENTRA: s = un texto (se modifica directamente)
 *   HACE:  quita los espacios y tabuladores del final y del inicio.
 *   SALE:  nada (void). El texto queda recortado en el mismo parametro.
 */
void quitar_espacios(char *s) {
    int n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t')) s[--n] = '\0';
    int k = 0;
    while (s[k] == ' ' || s[k] == '\t') k++;
    memmove(s, s + k, n - k + 1);
}

/*
 * limpiar
 *   ENTRA: linea = la linea tal como esta en el archivo (se modifica
 *          directamente, por eso despues de llamarla queda ya limpia)
 *   HACE:  quita los comentarios (// y los de bloque, aunque ocupen varias
 *          lineas) y los espacios sobrantes. Respeta lo que esta entre
 *          comillas: un // dentro de "http://..." NO es un comentario.
 *   SALE:  1 si la linea termina con un texto entre comillas sin cerrar,
 *          0 si todo esta cerrado. La linea limpia queda en el mismo
 *          parametro (vacia si era solo un comentario).
 */
int limpiar(char *linea) {
    char nueva[256];            // aqui se va armando la linea sin comentarios
    int j = 0;                  // posicion donde se escribe en "nueva"
    int en_texto = 0;           // 1 si estamos dentro de un texto entre comillas

    for (int i = 0; linea[i] != '\0'; i++) {
        if (en_comentario) {                 // dentro de un comentario de bloque: no se copia nada
            i = fin_comentario(linea, i);
            if (linea[i] == '\0') break;
            continue;
        }
        if (en_texto) {                      // dentro de un texto: se copia todo tal cual
            nueva[j++] = linea[i];
            if (linea[i] == '\\' && linea[i + 1] != '\0') nueva[j++] = linea[++i];
            else if (linea[i] == '"') en_texto = 0;
            continue;
        }
        if (linea[i] == '/' && linea[i + 1] == '/') break;   // comentario de una linea
        if (linea[i] == '/' && linea[i + 1] == '*') {        // empieza un comentario de bloque
            en_comentario = 1;
            i++;
            continue;
        }
        if (linea[i] == '\'') {              // un caracter como 'a' o '"': se copia completo
            int fin = fin_caracter(linea, i);
            while (i <= fin && linea[i] != '\0') nueva[j++] = linea[i++];
            i--;
            continue;
        }
        if (linea[i] == '"') en_texto = 1;
        nueva[j++] = linea[i];
    }
    nueva[j] = '\0';
    quitar_espacios(nueva);
    strcpy(linea, nueva);
    return en_texto;
}


/*
 * ok
 *   ENTRA: num = numero de la linea, msg = por que esta bien
 *   HACE:  imprime "Linea N: [OK] mensaje" y suma 1 a total_ok.
 *   SALE:  nada (void).
 */
void ok(int num, char *msg) {
    printf("Linea %3d: [OK]     %s\n", num, msg);
    total_ok++;
}

/*
 * mal
 *   ENTRA: num = numero de la linea, msg = cual es el error
 *   HACE:  imprime "Linea N: [ERROR] mensaje", debajo la linea de codigo
 *          que causo el error (la guardada en "actual") y suma 1 a total_error.
 *   SALE:  nada (void).
 */
void mal(int num, char *msg) {
    printf("Linea %3d: [ERROR]  %s\n", num, msg);
    if (actual[0] != '\0') printf("           >> %s\n", actual);
    total_error++;
}

/*
 * aviso
 *   ENTRA: num = numero de la linea, msg = que conviene revisar
 *   HACE:  igual que mal(), pero un aviso NO es un error: es algo
 *          sospechoso que puede estar bien. Suma 1 a total_aviso.
 *   SALE:  nada (void).
 */
void aviso(int num, char *msg) {
    printf("Linea %3d: [AVISO]  %s\n", num, msg);
    if (actual[0] != '\0') printf("           >> %s\n", actual);
    total_aviso++;
}


/*
 * contar_llave
 *   ENTRA: c = '{' o '}', num = numero de la linea
 *   HACE:  si es '{', guarda en la pila la linea donde se abrio.
 *          Si es '}', baja la pila; si no habia llave abierta, da error.
 *   SALE:  nada (void).
 */
void contar_llave(char c, int num) {
    if (c == '{') {
        if (nllaves < 100) pila[nllaves] = num;
        nllaves++;
    } else if (nllaves == 0) {
        mal(num, "'}' de mas: no hay '{' que abrir");
    } else {
        nllaves--;
    }
}

/*
 * contar
 *   ENTRA: l = la linea ya limpia, num = numero de la linea
 *   HACE:  recorre la linea y cuenta SIN mirar lo que esta dentro de
 *          comillas (asi printf("(") no confunde al programa): las
 *          comillas, los parentesis (abre y cierra) y las llaves.
 *   SALE:  nada (void). El resultado queda en las variables globales.
 */
void contar(char *l, int num) {
    int en_texto = 0;

    for (int i = 0; l[i] != '\0'; i++) {
        if (en_texto) {                      // dentro de un texto: ignorar hasta la comilla de cierre
            if (l[i] == '\\' && l[i + 1] != '\0') i++;
            else if (l[i] == '"') {
                en_texto = 0;
                comillas++;
            }
            continue;
        }
        if (l[i] == '\'') {                  // un caracter como 'a' o '(': se salta completo
            i = fin_caracter(l, i);
            if (l[i] == '\0') break;
            continue;
        }
        if (l[i] == '"') {
            en_texto = 1;
            comillas++;
        }
        else if (l[i] == '(') abre++;
        else if (l[i] == ')') cierra++;
        else if (l[i] == '{' || l[i] == '}') contar_llave(l[i], num);
    }
}



/*
 * es_llamada
 *   ENTRA: l = la linea, nombre = un arreglo de char donde se guardara
 *          el nombre encontrado
 *   HACE:  lee las letras, numeros y guiones bajos del inicio de la linea
 *          y comprueba que despues venga un '(' (aunque haya espacios:
 *          acepta "it(x)" y tambien "it (x)").
 *   SALE:  1 si parece una llamada a funcion, 0 si no. Deja el nombre
 *          leido en "nombre".
 */
int es_llamada(char *l, char *nombre) {
    int i = 0;
    while (isalnum(l[i]) || l[i] == '_') {
        nombre[i] = l[i];
        i++;
    }
    nombre[i] = '\0';

    int k = i;
    while (l[k] == ' ') k++;               // permitir espacios antes del '('
    return i > 0 && l[k] == '(';
}

/*
 * conocida
 *   ENTRA: nombre = el nombre de una funcion, por ejemplo "printf"
 *   HACE:  lo busca en la lista global conocidas[].
 *   SALE:  1 si esta en la lista, 0 si no.
 */
int conocida(char *nombre) {
    for (int k = 0; conocidas[k] != NULL; k++)
        if (strcmp(nombre, conocidas[k]) == 0) return 1;
    return 0;
}


/*
 * abrir_texto
 *   ENTRA: l = la linea, num = numero de linea, nombre = "printf" o "scanf"
 *   HACE:  comprueba que despues del nombre venga un '(' y que el primer
 *          argumento empiece con comillas.
 *   SALE:  la posicion justo despues de la comilla de apertura,
 *          o -1 si hay un error (ya impreso).
 */
int abrir_texto(char *l, int num, char *nombre) {
    char texto[200];
    int i = strlen(nombre);

    while (l[i] == ' ') i++;
    if (l[i] != '(') {
        sprintf(texto, "falta '(' despues de %s", nombre);
        mal(num, texto);
        return -1;
    }
    i++;
    while (l[i] == ' ') i++;
    if (l[i] != '"') {
        sprintf(texto, "%s debe empezar con un texto entre comillas", nombre);
        mal(num, texto);
        return -1;
    }
    return i + 1;
}

/*
 * contar_formatos
 *   ENTRA: l = la linea, pos = posicion actual (dentro del texto),
 *          num = numero de linea, nombre = "printf" o "scanf",
 *          tipos_f = arreglo donde se guarda la letra de cada %
 *   HACE:  recorre el texto contando los % validos (%d, %s, %f...).
 *          %% cuenta como un porcentaje normal. Al terminar, deja pos
 *          justo despues de la comilla de cierre y de los espacios.
 *   SALE:  cuantos % hay, o -1 si hay un error (ya impreso).
 */
int contar_formatos(char *l, int *pos, int num, char *nombre, char *tipos_f) {
    char texto[200];
    int i = *pos, especif = 0;

    while (l[i] != '\0' && l[i] != '"') {
        if (l[i] == '\\') {                  // un salto como \n o \t: se salta
            i++;
            if (l[i] != '\0') i++;
            continue;
        }
        if (l[i] != '%') { i++; continue; }
        i++;
        if (l[i] == '%') { i++; continue; }  // %% es un porcentaje normal
        while (l[i] != '\0' && strchr("0123456789.-+ lh", l[i]) != NULL) i++;   // como en %5.2f
        if (l[i] == '\0' || strchr("dicufsxXp", l[i]) == NULL) {
            sprintf(texto, "especificador de formato invalido despues de '%%' en %s", nombre);
            mal(num, texto);
            return -1;
        }
        if (especif < 20) tipos_f[especif] = l[i];
        especif++;
        i++;
    }
    if (l[i] != '"') {
        sprintf(texto, "falta la comilla de cierre del texto en %s", nombre);
        mal(num, texto);
        return -1;
    }
    i++;
    while (l[i] == ' ') i++;
    *pos = i;
    return especif;
}

/*
 * falta_ampersand
 *   ENTRA: c = primera letra del argumento, args = numero del argumento,
 *          especif = cuantos % hay, tipos_f = letra de cada %
 *   HACE:  en scanf, cada variable debe llevar & (menos las de %s).
 *   SALE:  1 si le falta el &, 0 si esta bien.
 */
int falta_ampersand(char c, int args, int especif, char *tipos_f) {
    return args <= especif && args <= 20 && tipos_f[args - 1] != 's' && c != '&';
}

/*
 * contar_argumentos
 *   ENTRA: l = la linea, pos = posicion de la primera coma, num = numero
 *          de linea, nombre = "printf" o "scanf", especif y tipos_f = lo
 *          que se obtuvo en contar_formatos()
 *   HACE:  cuenta los argumentos separados por comas (ignora las comas
 *          dentro de parentesis, textos y caracteres). En scanf revisa
 *          el &. Deja pos en el ')' que cierra la llamada.
 *   SALE:  cuantos argumentos hay, o -1 si hay un error (ya impreso).
 */
int contar_argumentos(char *l, int *pos, int num, char *nombre, int especif, char *tipos_f) {
    char texto[200];
    int es_scanf = strcmp(nombre, "scanf") == 0;
    int i = *pos + 1;                        // saltar la coma
    int args = 1, prof = 0, en_texto = 0, inicio = 1;

    while (l[i] != '\0') {
        char c = l[i];
        if (en_texto) {
            if (c == '\\' && l[i + 1] != '\0') i++;
            else if (c == '"') en_texto = 0;
            i++;
            continue;
        }
        if (inicio && c != ' ') {            // c es la primera letra de un argumento
            inicio = 0;
            if (es_scanf && falta_ampersand(c, args, especif, tipos_f)) {
                sprintf(texto, "scanf: al argumento %d le falta el & (ej. &variable)", args);
                mal(num, texto);
                return -1;
            }
        }
        if (c == '\'') {
            i = fin_caracter(l, i);
            if (l[i] == '\0') break;
        }
        else if (c == '"') en_texto = 1;
        else if (c == '(') prof++;
        else if (c == ')') {
            if (prof == 0) break;            // este ')' cierra el printf/scanf
            prof--;
        }
        else if (c == ',' && prof == 0) {    // una coma fuera de parentesis: nuevo argumento
            args++;
            inicio = 1;
        }
        i++;
    }
    if (inicio) {
        sprintf(texto, "falta un argumento despues de la coma en %s", nombre);
        mal(num, texto);
        return -1;
    }
    *pos = i;
    return args;
}

/*
 * revisar_llamada
 *   ENTRA: l = la linea, por ejemplo printf("a=%d", a);
 *          num = numero de linea, nombre = "printf" o "scanf"
 *   HACE:  usa las funciones de arriba para revisar, en orden: el '(' y
 *          las comillas, los % del texto, los argumentos; y al final el
 *          ')', el ';' y que haya tantos % como argumentos.
 *   SALE:  nada (void). Imprime OK o ERROR para esa linea.
 */
void revisar_llamada(char *l, int num, char *nombre) {
    char texto[200], tipos_f[20];
    int args = 0;

    int i = abrir_texto(l, num, nombre);
    if (i < 0) return;
    int especif = contar_formatos(l, &i, num, nombre, tipos_f);
    if (especif < 0) return;

    if (l[i] == ',') {
        args = contar_argumentos(l, &i, num, nombre, especif, tipos_f);
        if (args < 0) return;
    } else if (l[i] != ')') {
        sprintf(texto, "despues del texto se esperaba ',' o ')' en %s", nombre);
        mal(num, texto);
        return;
    }

    if (l[i] != ')') {
        sprintf(texto, "falta ')' de cierre en %s", nombre);
        mal(num, texto);
        return;
    }
    i++;
    while (l[i] == ' ') i++;

    if (l[i] != ';') {
        sprintf(texto, "falta ';' al final del %s", nombre);
        mal(num, texto);
    } else if (especif != args) {
        sprintf(texto, "%s tiene %d especificador(es) de formato pero %d argumento(s)", nombre, especif, args);
        mal(num, texto);
    } else {
        sprintf(texto, "%s correcto: comillas, formato, argumentos, ')' y ';'", nombre);
        ok(num, texto);
    }
}


/*
 * buscar_cierre
 *   ENTRA: l = la linea, i = posicion de un '(', puntos = donde se
 *          guarda cuantos ';' hay dentro del parentesis
 *   HACE:  busca el ')' que cierra ese '(' y cuenta los ';' de adentro.
 *   SALE:  la posicion del ')' que cierra, o -1 si nunca se cierra.
 */
int buscar_cierre(char *l, int i, int *puntos) {
    int prof = 0;
    *puntos = 0;
    for (; l[i] != '\0'; i++) {
        if (l[i] == '(') prof++;
        if (l[i] == ')') {
            prof--;
            if (prof == 0) return i;
        }
        if (l[i] == ';' && prof == 1) (*puntos)++;
    }
    return -1;
}

/*
 * control_con_error
 *   ENTRA: num = numero de linea, palabra = "if", "while", "for" o
 *          "switch", puntos = cuantos ';' hay dentro del parentesis
 *   HACE:  el for necesita exactamente 2 ';'. Los demas no deben tener.
 *   SALE:  1 si hay error (ya impreso), 0 si esta bien.
 */
int control_con_error(int num, char *palabra, int puntos) {
    char texto[200];
    int es_for = strcmp(palabra, "for") == 0;

    if (es_for && puntos != 2) {
        sprintf(texto, "el for necesita 2 ';' dentro del parentesis (tiene %d)", puntos);
        mal(num, texto);
        return 1;
    }
    if (!es_for && puntos > 0) {
        sprintf(texto, "'%s' no lleva ';' dentro del parentesis", palabra);
        mal(num, texto);
        return 1;
    }
    return 0;
}

/*
 * revisar_control
 *   ENTRA: l = la linea, por ejemplo for (int i = 0; i < 3; i++) {
 *          num = numero de linea, palabra = "if", "while", "for" o "switch"
 *   HACE:  revisa que haya '(' despues de la palabra, que el parentesis
 *          se cierre y que los ';' sean los correctos. Avisa si despues
 *          del ')' hay un ';' que deja vacio el cuerpo de un if o un for.
 *          Si despues del ')' hay otra instruccion en la misma linea,
 *          tambien la revisa llamando a revisar_linea().
 *   SALE:  nada (void). Imprime OK, AVISO o ERROR para esa linea.
 */
void revisar_control(char *l, int num, char *palabra) {
    char texto[200];
    int puntos;
    int i = strlen(palabra);

    while (l[i] == ' ') i++;
    if (l[i] != '(') {
        sprintf(texto, "'%s' necesita '(' despues de la palabra", palabra);
        mal(num, texto);
        return;
    }
    i = buscar_cierre(l, i, &puntos);
    if (i < 0) {
        sprintf(texto, "falta ')' para cerrar el '%s'", palabra);
        mal(num, texto);
        return;
    }
    if (control_con_error(num, palabra, puntos)) return;

    char *resto = l + i + 1;                 // lo que sigue despues del ')'
    while (*resto == ' ') resto++;
    if (*resto == ';' && (strcmp(palabra, "if") == 0 || strcmp(palabra, "for") == 0)) {
        sprintf(texto, "'%s(...)' seguido de ';': el cuerpo queda vacio, revisa si es intencional", palabra);
        aviso(num, texto);
        return;
    }
    sprintf(texto, "'%s' correcto", palabra);
    ok(num, texto);
    if (*resto != '\0' && *resto != '{' && strcmp(resto, ";") != 0)
        revisar_linea(resto, num);           // si hay algo mas en la linea, tambien se revisa
}



/*
 * es_tipo
 *   ENTRA: l = una linea
 *   HACE:  comprueba si empieza con un tipo de la lista global tipos[].
 *   SALE:  1 si empieza con un tipo, 0 si no.
 */
int es_tipo(char *l) {
    for (int t = 0; tipos[t] != NULL; t++)
        if (empieza(l, tipos[t])) return 1;
    return 0;
}

/*
 * es_tipo_palabra
 *   ENTRA: p = una palabra suelta, por ejemplo "int"
 *   HACE:  la busca en la lista global tipos[].
 *   SALE:  1 si es un tipo de dato, 0 si no.
 */
int es_tipo_palabra(char *p) {
    for (int k = 0; tipos[k] != NULL; k++)
        if (strcmp(p, tipos[k]) == 0) return 1;
    return 0;
}

/*
 * leer_nombre
 *   ENTRA: l = una linea que empieza con un tipo, pos = donde se guarda
 *          la posicion final, nombre = arreglo donde se guarda el nombre
 *   HACE:  salta los tipos (acepta varios, como "unsigned long int") y
 *          lee el nombre que viene despues. Deja pos despues del nombre
 *          y de los espacios.
 *   SALE:  1 si el nombre es valido, 0 si no (por ejemplo "float 3x;").
 */
int leer_nombre(char *l, int *pos, char *nombre) {
    int i = 0, j = 0;

    while (es_tipo(l + i)) {
        while (isalnum(l[i]) || l[i] == '_') i++;
        while (l[i] == ' ' || l[i] == '*') i++;
    }
    if (!(isalpha(l[i]) || l[i] == '_')) return 0;

    while ((isalnum(l[i]) || l[i] == '_') && j < 49) nombre[j++] = l[i++];
    nombre[j] = '\0';
    while (l[i] == ' ') i++;
    *pos = i;
    return 1;
}

/*
 * revisar_funcion
 *   ENTRA: l = la linea, num = numero de linea, nombre = nombre de la funcion
 *   HACE:  si se llama main, marca hay_main = 1. Revisa que los parentesis
 *          cierren y que la linea termine en ')', ';' o '{'.
 *   SALE:  nada (void). Imprime OK o ERROR.
 */
void revisar_funcion(char *l, int num, char *nombre) {
    char texto[200];
    char ultimo = l[strlen(l) - 1];

    if (strcmp(nombre, "main") == 0) hay_main = 1;
    if (abre != cierra) {
        sprintf(texto, "parentesis sin cerrar en la funcion '%s'", nombre);
        mal(num, texto);
    } else if (ultimo == '{' || ultimo == ')' || ultimo == ';') {
        sprintf(texto, "funcion '%s' correcta", nombre);
        ok(num, texto);
    } else {
        sprintf(texto, "la funcion '%s' debe terminar en ')', ';' o '{'", nombre);
        mal(num, texto);
    }
}

/*
 * revisar_variable
 *   ENTRA: l = la linea, num = numero de linea, nombre = nombre de la variable
 *   HACE:  si tiene '=', revisa que haya un valor despues (int b = ; es
 *          error). Revisa que termine en ';'.
 *   SALE:  nada (void). Imprime OK o ERROR.
 */
void revisar_variable(char *l, int num, char *nombre) {
    char texto[200];
    char ultimo = l[strlen(l) - 1];
    char *igual = strchr(l, '=');

    if (igual != NULL) {
        igual++;
        while (*igual == ' ') igual++;
        if (*igual == ';' || *igual == ',' || *igual == '\0') {
            sprintf(texto, "falta el valor despues de '=' en '%s'", nombre);
            mal(num, texto);
            return;
        }
    }
    if (ultimo != ';') {
        sprintf(texto, "falta ';' al final de la declaracion de '%s'", nombre);
        mal(num, texto);
    } else {
        sprintf(texto, "declaracion de '%s' correcta", nombre);
        ok(num, texto);
    }
}

/*
 * revisar_declaracion
 *   ENTRA: l = una linea que empieza con un tipo, num = numero de linea
 *   HACE:  lee el nombre y decide: si va seguido de '(' es una funcion,
 *          si no, es una variable.
 *   SALE:  nada (void). Imprime OK o ERROR.
 */
void revisar_declaracion(char *l, int num) {
    char nombre[50];
    int i = 0;

    if (!leer_nombre(l, &i, nombre)) {
        mal(num, "falta un nombre valido despues del tipo (no puede empezar con numero)");
        return;
    }
    if (l[i] == '(') revisar_funcion(l, num, nombre);
    else revisar_variable(l, num, nombre);
}



/*
 * existe_var
 *   ENTRA: nombre = un nombre de variable, funcion o constante
 *   HACE:  lo busca en la lista global vars[].
 *   SALE:  1 si ya esta guardado, 0 si no.
 */
int existe_var(char *nombre) {
    for (int k = 0; k < nvars; k++)
        if (strcmp(vars[k], nombre) == 0) return 1;
    return 0;
}

/*
 * agregar_var
 *   ENTRA: nombre = el nombre que se acaba de declarar
 *   HACE:  lo guarda en vars[] si todavia no estaba y si queda espacio.
 *   SALE:  nada (void).
 */
void agregar_var(char *nombre) {
    if (nvars < 200 && !existe_var(nombre)) strcpy(vars[nvars++], nombre);
}

/*
 * es_reservada
 *   ENTRA: p = una palabra suelta, por ejemplo "while"
 *   HACE:  la busca en la lista global reservadas[].
 *   SALE:  1 si es una palabra propia del lenguaje C, 0 si no.
 */
int es_reservada(char *p) {
    for (int k = 0; reservadas[k] != NULL; k++)
        if (strcmp(p, reservadas[k]) == 0) return 1;
    return 0;
}

/*
 * saltar_literal
 *   ENTRA: l = la linea, i = posicion de una comilla doble o simple
 *   HACE:  salta el texto ("...") o el caracter ('a') completo.
 *   SALE:  la posicion justo despues del texto o caracter.
 */
int saltar_literal(char *l, int i) {
    if (l[i] == '"') i = fin_texto(l, i);
    else i = fin_caracter(l, i);
    if (l[i] != '\0') i++;
    return i;
}

/*
 * leer_palabra
 *   ENTRA: l = la linea, i = posicion donde empieza una palabra,
 *          p = arreglo donde se guarda (maximo 49 letras)
 *   HACE:  copia las letras, numeros y guiones bajos de la palabra.
 *   SALE:  la posicion justo despues de la palabra.
 */
int leer_palabra(char *l, int i, char *p) {
    int j = 0;
    while ((isalnum(l[i]) || l[i] == '_') && j < 49) p[j++] = l[i++];
    p[j] = '\0';
    while (isalnum(l[i]) || l[i] == '_') i++;    // nombres muy largos: saltar el resto
    return i;
}

/*
 * es_campo
 *   ENTRA: l = la linea, i = posicion donde empieza una palabra
 *   HACE:  mira si la palabra va despues de '.' o '->' (persona.nombre).
 *   SALE:  1 si es un campo de estructura, 0 si no.
 */
int es_campo(char *l, int i) {
    return i > 0 && (l[i - 1] == '.' || (i > 1 && l[i - 1] == '>' && l[i - 2] == '-'));
}

/*
 * usar_palabra
 *   ENTRA: l = la linea, i = posicion despues de la palabra, p = la palabra,
 *          num = numero de linea, nueva = 1 si la palabra se esta declarando
 *   HACE:  si es un tipo, lo anota (la siguiente palabra se declara). Si es
 *          reservada o una llamada a funcion, la ignora. Si se esta
 *          declarando, la guarda. Si no, es un USO: si no existe, da aviso.
 *   SALE:  nada (void). Puede cambiar *nueva.
 */
void usar_palabra(char *l, int i, char *p, int num, int *nueva) {
    char texto[200];

    if (es_tipo_palabra(p)) { *nueva = 1; return; }
    if (es_reservada(p)) return;
    if (*nueva) {                            // viene despues de un tipo: se esta declarando
        agregar_var(p);
        *nueva = 0;
        return;
    }
    while (l[i] == ' ') i++;
    if (l[i] == '(') return;                 // es una llamada a funcion: no es variable

    if (!existe_var(p) && !conocida(p)) {
        sprintf(texto, "posible variable no declarada: '%s'", p);
        aviso(num, texto);
        agregar_var(p);                      // para avisar solo una vez
    }
}

/*
 * palabras
 *   ENTRA: l = una linea ya limpia, num = numero de linea
 *   HACE:  lee la linea palabra por palabra, saltando textos, caracteres
 *          y numeros. En "int a, b;" la coma anuncia otra variable nueva.
 *          Cada palabra se manda a usar_palabra().
 *   SALE:  nada (void). Solo imprime avisos.
 */
void palabras(char *l, int num) {
    char p[50];
    int i = 0, prof = 0, nueva = 0;
    int decl = es_tipo(l);                   // 1 si la linea empieza con un tipo: int a, b;

    while (l[i] != '\0') {
        char c = l[i];
        if (c == '"' || c == '\'') { i = saltar_literal(l, i); continue; }
        if (isdigit(c)) {                    // numeros: 10, 3.14, 0x1F
            while (isalnum(l[i]) || l[i] == '.') i++;
            continue;
        }
        if (c == '(' || c == '[' || c == '{') prof++;
        if (c == ')' || c == ']' || c == '}') prof--;
        if (c == ',' && prof == 0 && decl) nueva = 1;

        if (isalpha(c) || c == '_') {
            int inicio = i;
            i = leer_palabra(l, i, p);
            if (!es_campo(l, inicio)) usar_palabra(l, i, p, num, &nueva);
            continue;
        }
        i++;
    }
}


/*
 * guardar_define
 *   ENTRA: l = una linea que empieza con #define
 *   HACE:  guarda el nombre de la constante como conocido.
 *   SALE:  nada (void).
 */
void guardar_define(char *l) {
    char nombre[50];
    char *p = l + 7;
    int j = 0;

    while (*p == ' ') p++;
    while ((isalnum(*p) || *p == '_') && j < 49) nombre[j++] = *p++;
    nombre[j] = '\0';
    agregar_var(nombre);
}

/*
 * revisar_directiva
 *   ENTRA: l = una linea que empieza con '#', num = numero de linea
 *   HACE:  en #include revisa que lleve <x.h> o "x.h". En #define guarda
 *          el nombre. Las demas directivas se aceptan.
 *   SALE:  nada (void). Imprime OK o ERROR.
 */
void revisar_directiva(char *l, int num) {
    if (strncmp(l, "#include", 8) == 0) {
        if ((strchr(l, '<') && strchr(l, '>')) || comillas == 2)
            ok(num, "include bien");
        else
            mal(num, "el include debe ser <x.h> o \"x.h\"");
        return;
    }
    if (strncmp(l, "#define", 7) == 0) guardar_define(l);
    ok(num, "directiva correcta");
}

/*
 * revisar_llaves
 *   ENTRA: l = una linea que empieza con '{' o '}', num = numero de linea
 *   HACE:  la acepta como llave de bloque. Si despues hay mas cosas en la
 *          misma linea (por ejemplo "} else {"), las revisa tambien.
 *   SALE:  nada (void).
 */
void revisar_llaves(char *l, int num) {
    char *resto = l + 1;

    ok(num, "llave de bloque");
    while (*resto == ' ') resto++;
    if (*resto != '\0' && strcmp(resto, ";") != 0) revisar_linea(resto, num);
}

/*
 * revisar_else_do
 *   ENTRA: l = una linea que empieza con else o do, num = numero de linea
 *   HACE:  acepta la palabra y revisa lo que siga en la misma linea.
 *   SALE:  nada (void).
 */
void revisar_else_do(char *l, int num) {
    char texto[100];
    int n = (l[0] == 'e') ? 4 : 2;           // largo de la palabra: else = 4, do = 2
    char *resto = l + n;

    while (*resto == ' ') resto++;
    sprintf(texto, "'%s' correcto", (n == 4) ? "else" : "do");
    ok(num, texto);
    if (*resto != '\0') revisar_linea(resto, num);
}

/*
 * revisar_etiqueta
 *   ENTRA: l = una linea que empieza con case o default, num = numero de linea
 *   HACE:  revisa que lleve ':'.
 *   SALE:  nada (void). Imprime OK o ERROR.
 */
void revisar_etiqueta(char *l, int num) {
    if (strchr(l, ':') != NULL) ok(num, "etiqueta case/default correcta");
    else mal(num, "falta ':' en el case/default");
}

/*
 * revisar_salto
 *   ENTRA: l = una linea que empieza con break, continue o return,
 *          num = numero de linea
 *   HACE:  revisa que termine en ';'.
 *   SALE:  nada (void). Imprime OK o ERROR.
 */
void revisar_salto(char *l, int num) {
    char ultimo = l[strlen(l) - 1];
    int es_return = empieza(l, "return");

    if (ultimo == ';') ok(num, es_return ? "return correcto" : "break/continue correcto");
    else mal(num, es_return ? "falta ';' al final del return" : "falta ';' despues de break/continue");
}

/*
 * revisar_funcion_llamada
 *   ENTRA: l = la linea, num = numero de linea, fn = nombre de la funcion
 *   HACE:  revisa los parentesis, que el nombre se conozca (las funciones
 *          declaradas en el archivo tambien cuentan) y que termine en ';'.
 *          Si el nombre no se conoce y la linea termina en '{', sugiere
 *          que quiza quiso escribir if, for o while.
 *   SALE:  nada (void). Imprime OK o ERROR.
 */
void revisar_funcion_llamada(char *l, int num, char *fn) {
    char texto[400];
    char ultimo = l[strlen(l) - 1];

    if (abre != cierra) {
        sprintf(texto, "parentesis sin cerrar en %s(...)", fn);
        mal(num, texto);
    } else if (!conocida(fn) && !existe_var(fn)) {
        if (ultimo == '{')
            sprintf(texto, "'%s' no es una palabra de C (quisiste escribir if, for o while?)", fn);
        else
            sprintf(texto, "no conozco la funcion '%s' (revisa como la escribiste)", fn);
        mal(num, texto);
    } else if (ultimo != ';') {
        sprintf(texto, "falta ';' despues de %s(...)", fn);
        mal(num, texto);
    } else {
        sprintf(texto, "llamada a %s correcta", fn);
        ok(num, texto);
    }
}

/*
 * revisar_sentencia
 *   ENTRA: l = una linea que no es de ningun tipo especial, num = numero de linea
 *   HACE:  si es una llamada a funcion la revisa. Si no, revisa los
 *          parentesis y que termine en ';' (o en '{' o '}'). Si termina en
 *          coma u operador, avisa que la sentencia sigue abajo.
 *   SALE:  nada (void). Imprime OK, AVISO o ERROR.
 */
void revisar_sentencia(char *l, int num) {
    char fn[256];
    char ultimo = l[strlen(l) - 1];

    if (es_llamada(l, fn)) revisar_funcion_llamada(l, num, fn);
    else if (abre != cierra) mal(num, "parentesis sin cerrar");
    else if (ultimo == ';' || ultimo == '{' || ultimo == '}') ok(num, "linea correcta");
    else if (strchr(",(+-*/&|=", ultimo) != NULL) aviso(num, "la sentencia parece seguir en la siguiente linea");
    else mal(num, "falta ';' al final de la linea");
}

/*
 * revisar_linea
 *   ENTRA: l = una linea ya limpia y no vacia, num = numero de linea
 *   HACE:  mira como empieza la linea y la manda a la funcion que le
 *          corresponde. Se usa la primera que coincida, en este orden:
 *            #           -> revisar_directiva()
 *            printf/scanf-> revisar_llamada()
 *            { o }       -> revisar_llaves()
 *            else, do    -> revisar_else_do()
 *            if, while, for, switch -> revisar_control()
 *            case/default-> revisar_etiqueta()
 *            break, continue, return -> revisar_salto()
 *            int, float...-> revisar_declaracion()
 *            lo demas    -> revisar_sentencia()
 *          Al final llama a palabras() para avisar de variables que no
 *          existen. Se llama a si misma cuando hay varias cosas en una
 *          linea, por ejemplo "} else {" o "if (x) printf(...);".
 *   SALE:  nada (void). Imprime el resultado de la linea.
 */
void revisar_linea(char *l, int num) {
    if (l[0] == '#') revisar_directiva(l, num);
    else if (empieza(l, "printf")) revisar_llamada(l, num, "printf");
    else if (empieza(l, "scanf")) revisar_llamada(l, num, "scanf");
    else if (l[0] == '{' || l[0] == '}') revisar_llaves(l, num);
    else if (empieza(l, "else") || empieza(l, "do")) revisar_else_do(l, num);
    else if (empieza(l, "if")) revisar_control(l, num, "if");
    else if (empieza(l, "while")) revisar_control(l, num, "while");
    else if (empieza(l, "for")) revisar_control(l, num, "for");
    else if (empieza(l, "switch")) revisar_control(l, num, "switch");
    else if (empieza(l, "case") || empieza(l, "default")) revisar_etiqueta(l, num);
    else if (empieza(l, "break") || empieza(l, "continue") || empieza(l, "return")) revisar_salto(l, num);
    else if (es_tipo(l)) revisar_declaracion(l, num);
    else revisar_sentencia(l, num);

    // Al final se revisan las variables (menos directivas y case/default).
    if (l[0] != '#' && !empieza(l, "case") && !empieza(l, "default"))
        palabras(l, num);
}


/*
 * abrir_archivo
 *   ENTRA: nada
 *   HACE:  busca la carpeta HOME, arma la ruta (HOME + "/" + ARCHIVO)
 *          y abre el archivo para leer.
 *   SALE:  el archivo abierto, o NULL si no hay HOME o no se pudo abrir
 *          (el mensaje de error ya se imprimio).
 */
FILE *abrir_archivo() {
    char ruta[300];
    char *home = getenv("HOME");             // carpeta personal, ej: /home/maxim

    if (home == NULL) {
        printf("No se encontro la variable HOME\n");
        return NULL;
    }
    snprintf(ruta, sizeof(ruta), "%s/%s", home, ARCHIVO);

    FILE *f = fopen(ruta, "r");
    if (f == NULL) {
        printf("No se pudo abrir el archivo: %s\n", ruta);
        return NULL;
    }
    printf("Leyendo: %s\n\n", ruta);
    return f;
}

/*
 * procesar_linea
 *   ENTRA: linea = una linea recien leida del archivo, num = su numero
 *   HACE:  le quita el salto de linea, la limpia, cuenta sus simbolos y
 *          la manda a revisar. Si quedo un texto sin cerrar, da error.
 *          Las lineas vacias o de solo comentario se saltan.
 *   SALE:  nada (void).
 */
void procesar_linea(char *linea, int num) {
    linea[strcspn(linea, "\r\n")] = '\0';            // quitar el salto de linea

    int abierta = limpiar(linea);                    // 1 si quedo un texto sin cerrar
    if (linea[0] == '\0') return;

    strcpy(actual, linea);                           // guardarla para mostrarla si hay error
    abre = 0; cierra = 0; comillas = 0;              // reiniciar los contadores de la linea
    contar(linea, num);

    if (abierta) mal(num, "texto sin cerrar (falta la comilla \")");
    else revisar_linea(linea, num);
}

/*
 * revisar_archivo
 *   ENTRA: f = el archivo ya abierto
 *   HACE:  lee el archivo linea por linea y manda cada una a procesar_linea().
 *   SALE:  cuantas lineas tiene el archivo.
 */
int revisar_archivo(FILE *f) {
    char linea[256];
    int num = 0;

    while (fgets(linea, sizeof(linea), f)) {
        num++;
        procesar_linea(linea, num);
    }
    return num;
}

/*
 * revision_final
 *   ENTRA: num = cuantas lineas tenia el archivo
 *   HACE:  revisa lo que depende de todo el archivo: comentario de bloque
 *          sin cerrar, llaves que quedaron abiertas (con la linea donde
 *          se abrieron) y que exista main.
 *   SALE:  nada (void).
 */
void revision_final(int num) {
    char texto[200];

    actual[0] = '\0';                                // ya no hay una linea que mostrar
    if (en_comentario) mal(num, "comentario de bloque sin cerrar");

    for (int k = (nllaves < 100 ? nllaves : 100) - 1; k >= 0; k--) {
        sprintf(texto, "la llave '{' de la linea %d nunca se cierra", pila[k]);
        mal(num, texto);
    }
    if (!hay_main) mal(num, "no se encontro la funcion main");
}

/*
 * resumen
 *   ENTRA: num = cuantas lineas tenia el archivo
 *   HACE:  imprime los totales y si el codigo quedo bien o hay que corregir.
 *   SALE:  nada (void).
 */
void resumen(int num) {
    printf("\n===== RESUMEN =====\n");
    printf("Lineas leidas: %d\n", num);
    printf("Correctas:     %d\n", total_ok);
    printf("Errores:       %d\n", total_error);
    printf("Avisos:        %d\n", total_aviso);
    if (total_error == 0) printf("\nResultado: el codigo esta bien estructurado\n");
    else printf("\nResultado: corrige los errores y vuelve a revisar\n");
}

/*
 * main
 *   ENTRA: nada
 *   HACE:  abre el archivo, lo revisa, cierra, hace las revisiones finales
 *          y muestra el resumen.
 *   SALE:  0 si el codigo revisado no tiene errores, 1 si tiene errores
 *          o si no pudo abrir el archivo.
 */
int main() {
    FILE *f = abrir_archivo();
    if (f == NULL) return 1;

    int num = revisar_archivo(f);
    fclose(f);

    revision_final(num);
    resumen(num);
    return total_error == 0 ? 0 : 1;
}