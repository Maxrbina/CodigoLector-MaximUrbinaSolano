#include <stdio.h>
#include <stdlib.h>   // getenv
#include <string.h>
#include <ctype.h>

// Archivo a revisar. Se busca dentro de la carpeta HOME del usuario que ejecuta el programa
// (en Linux en ingles seria "Downloads/ejemplo.txt")
#define ARCHIVO "Descargas/ejemplo.txt"

int total_ok = 0, total_error = 0;                    // contadores del resumen
int pila[100];                          // linea donde se abrio cada llave {
int nllaves = 0;                          // cuantas llaves siguen abiertas
int abre = 0, cierra = 0, comillas = 0;              // simbolos de la linea actual
char actual[256];                                    // la linea actual (para mostrarla si hay error)
int en_comentario = 0;   // 1 si estamos dentro de un /* ... */
int total_aviso = 0;     // contador de avisos
int hay_main = 0;        // 1 si se encontro la funcion main

void revisar_linea(char *l, int num);   // prototipo: se usa antes de definirla

// 1 si la linea empieza con la palabra completa (ej: "if" si, "iface" no)
int empieza(char *l, char *palabra) {
    int n = strlen(palabra);
    return strncmp(l, palabra, n) == 0 && !(isalnum(l[n]) || l[n] == '_');
}

// ayuda: l[i] es una comilla simple ('). Devuelve la posicion donde se cierra ('a', '\n', '"')
int fin_caracter(char *l, int i) {
    i++;
    while (l[i] != '\0' && l[i] != '\'') {
        if (l[i] == '\\' && l[i + 1] != '\0') i++;
        i++;
    }
    return i;
}

// quita espacios y comentarios de la linea. Devuelve 1 si quedo un texto sin cerrar
int limpiar(char *linea) {
    char nueva[256];
    int j = 0, en_texto = 0;

    for (int i = 0; linea[i] != '\0'; i++) {
        if (en_comentario) {                       // dentro de /* ... */
            if (linea[i] == '*' && linea[i + 1] == '/') {
                en_comentario = 0;
                i++;
            }
            continue;
        }
        if (en_texto) {                            // dentro de "..."
            nueva[j++] = linea[i];
            if (linea[i] == '\\' && linea[i + 1] != '\0') nueva[j++] = linea[++i];
            else if (linea[i] == '"') en_texto = 0;
            continue;
        }
        if (linea[i] == '/' && linea[i + 1] == '/') break;     // comentario //
        if (linea[i] == '/' && linea[i + 1] == '*') {          // empieza /* ... */
            en_comentario = 1;
            i++;
            continue;
        }
        if (linea[i] == '\'') {                    // un caracter como 'a' o '"'
            int fin = fin_caracter(linea, i);
            while (i <= fin && linea[i] != '\0') nueva[j++] = linea[i++];
            i--;
            continue;
        }
        if (linea[i] == '"') en_texto = 1;
        nueva[j++] = linea[i];
    }
    nueva[j] = '\0';

    while (j > 0 && (nueva[j - 1] == ' ' || nueva[j - 1] == '\t')) nueva[--j] = '\0';   // espacios del final
    int k = 0;
    while (nueva[k] == ' ' || nueva[k] == '\t') k++;                                     // espacios del inicio
    strcpy(linea, nueva + k);
    return en_texto;
}

// ---------- mensajes (antes se repetia el printf y el errores++ en cada linea) ----------
void ok(int num, char *msg) {
    printf("Linea %3d: [OK]     %s\n", num, msg);
    total_ok++;
}

void mal(int num, char *msg) {
    printf("Linea %3d: [ERROR]  %s\n", num, msg);
    if (actual[0] != '\0') printf("           >> %s\n", actual);   // muestra la linea con el error
    total_error++;
}

// un aviso no es un error: es algo que conviene revisar
void aviso(int num, char *msg) {
    printf("Linea %3d: [AVISO]  %s\n", num, msg);
    if (actual[0] != '\0') printf("           >> %s\n", actual);
    total_aviso++;
}

// cuenta comillas, parentesis y llaves de la linea (sin contar lo que esta dentro de comillas)
// los parentesis se comparan linea por linea (abre contra cierra);
// las llaves se guardan en una pila con el numero de linea donde se abrieron
void contar(char *l, int num) {
    int en_texto = 0;
    for (int i = 0; l[i] != '\0'; i++) {
        if (en_texto) {
            if (l[i] == '\\' && l[i + 1] != '\0') i++;
            else if (l[i] == '"') {
                en_texto = 0;
                comillas++;
            }
            continue;
        }
        if (l[i] == '\'') {
            i = fin_caracter(l, i);
            if (l[i] == '\0') break;
            continue;
        }
        if (l[i] == '"') {
            en_texto = 1;
            comillas++;
        }
        else if (l[i] == '(') {
            abre++;
        }
        else if (l[i] == ')') {
            cierra++;
        }
        else if (l[i] == '{') {
            if (nllaves < 100) pila[nllaves] = num;     // guardar en que linea se abrio
            nllaves++;
        }
        else if (l[i] == '}') {
            if (nllaves == 0) mal(num, "'}' de mas: no hay '{' que abrir");
            else nllaves--;
        }
    }
}

// saca el nombre antes del '(' y dice si la linea es una llamada a funcion
int es_llamada(char *l, char *nombre) {
    int i = 0;
    while ((l[i] >= 'a' && l[i] <= 'z') || (l[i] >= 'A' && l[i] <= 'Z') ||
           (l[i] >= '0' && l[i] <= '9') || l[i] == '_') {
        nombre[i] = l[i];
        i++;
    }
    nombre[i] = '\0';
    return i > 0 && l[i] == '(';
}

// funciones que el programa conoce (si usas una tuya, agregala aqui)
char *conocidas[] = {"printf", "scanf", "puts", "gets", "fgets", "getchar", "putchar",
                     "strlen", "strcpy", "strcmp", "strcat", "fopen", "fclose",
                     "malloc", "free", "exit", "rand", "srand", "abs", "sqrt", "pow", NULL};

int conocida(char *nombre) {
    for (int k = 0; conocidas[k] != NULL; k++)
        if (strcmp(nombre, conocidas[k]) == 0) return 1;
    return 0;
}

// revisa printf(...) y scanf(...): comillas, % y argumentos
void revisar_llamada(char *l, int num, char *nombre) {
    char texto[200];
    int i = strlen(nombre);
    int especif = 0, args = 0;
    int es_scanf = strcmp(nombre, "scanf") == 0;
    char tipos_f[20];                       // guarda el tipo de cada % (d, s, f ...)

    while (l[i] == ' ') i++;
    if (l[i] != '(') {
        sprintf(texto, "falta '(' despues de %s", nombre);
        mal(num, texto);
        return;
    }
    i++;
    while (l[i] == ' ') i++;
    if (l[i] != '"') {
        sprintf(texto, "%s debe empezar con un texto entre comillas", nombre);
        mal(num, texto);
        return;
    }
    i++;

    // recorrer el texto contando los % (%d, %s, %f ...)
    while (l[i] != '\0' && l[i] != '"') {
        if (l[i] == '\\') {                 // salto como \n, \t o \"
            i++;
            if (l[i] != '\0') i++;
            continue;
        }
        if (l[i] == '%') {
            i++;
            if (l[i] == '%') {              // %% es un % normal
                i++;
                continue;
            }
            while (l[i] != '\0' && strchr("0123456789.-+ lh", l[i]) != NULL) i++;
            if (l[i] != '\0' && strchr("dicufsxXp", l[i]) != NULL) {
                if (especif < 20) tipos_f[especif] = l[i];
                especif++;
                i++;
            } else {
                sprintf(texto, "especificador de formato invalido despues de '%%' en %s", nombre);
                mal(num, texto);
                return;
            }
            continue;
        }
        i++;
    }
    if (l[i] != '"') {
        sprintf(texto, "falta la comilla de cierre del texto en %s", nombre);
        mal(num, texto);
        return;
    }
    i++;
    while (l[i] == ' ') i++;

    // contar los argumentos que van despues de las comas
    if (l[i] == ',') {
        int prof = 0, en_texto = 0, inicio = 1;
        args = 1;
        i++;
        while (l[i] != '\0') {
            char c = l[i];
            if (en_texto) {
                if (c == '\\' && l[i + 1] != '\0') i++;
                else if (c == '"') en_texto = 0;
                i++;
                continue;
            }
            if (inicio && c != ' ') {       // c es la primera letra de un argumento
                inicio = 0;
                if (es_scanf && args <= especif && args <= 20 && tipos_f[args - 1] != 's' && c != '&') {
                    sprintf(texto, "scanf: al argumento %d le falta el & (ej. &variable)", args);
                    mal(num, texto);
                    return;
                }
            }
            if (c == '\'') {
                i = fin_caracter(l, i);
                if (l[i] == '\0') break;
            }
            else if (c == '"') en_texto = 1;
            else if (c == '(') prof++;
            else if (c == ')') {
                if (prof == 0) break;
                prof--;
            }
            else if (c == ',' && prof == 0) {
                args++;
                inicio = 1;
            }
            i++;
        }
        if (inicio) {
            sprintf(texto, "falta un argumento despues de la coma en %s", nombre);
            mal(num, texto);
            return;
        }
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

// revisa if / while / for / switch
void revisar_control(char *l, int num, char *palabra) {
    char texto[200];
    int i = strlen(palabra), prof = 0, puntos = 0;
    int es_for = strcmp(palabra, "for") == 0;

    while (l[i] == ' ') i++;
    if (l[i] != '(') {
        sprintf(texto, "'%s' necesita '(' despues de la palabra", palabra);
        mal(num, texto);
        return;
    }
    for (; l[i] != '\0'; i++) {             // buscar el ')' que cierra, contando los ';' de adentro
        if (l[i] == '(') prof++;
        if (l[i] == ')') {
            prof--;
            if (prof == 0) break;
        }
        if (l[i] == ';' && prof == 1) puntos++;
    }
    if (prof != 0) {
        sprintf(texto, "falta ')' para cerrar el '%s'", palabra);
        mal(num, texto);
        return;
    }
    if (es_for && puntos != 2) {
        sprintf(texto, "el for necesita 2 ';' dentro del parentesis (tiene %d)", puntos);
        mal(num, texto);
        return;
    }
    if (!es_for && puntos > 0) {
        sprintf(texto, "'%s' no lleva ';' dentro del parentesis", palabra);
        mal(num, texto);
        return;
    }

    char *resto = l + i + 1;                // lo que sigue despues del ')'
    while (*resto == ' ') resto++;
    if (*resto == ';' && (strcmp(palabra, "if") == 0 || es_for)) {
        sprintf(texto, "'%s(...)' seguido de ';': el cuerpo queda vacio, revisa si es intencional", palabra);
        aviso(num, texto);
        return;
    }
    sprintf(texto, "'%s' correcto", palabra);
    ok(num, texto);
    if (*resto != '\0' && *resto != '{' && strcmp(resto, ";") != 0)
        revisar_linea(resto, num);          // si hay algo mas en la misma linea, tambien se revisa
}

char *tipos[] = {"int", "float", "double", "char", "long", "short", "unsigned", "signed", "void", "FILE", "size_t", NULL};

// 1 si la linea empieza con un tipo de dato
int es_tipo(char *l) {
    for (int t = 0; tipos[t] != NULL; t++)
        if (empieza(l, tipos[t])) return 1;
    return 0;
}

// revisa:  int a = 5;   float x;   int main() {
void revisar_declaracion(char *l, int num) {
    char nombre[50], texto[200];
    int i = 0, j = 0;
    char ultimo = l[strlen(l) - 1];

    while (es_tipo(l + i)) {                // saltar los tipos (ej: unsigned long int)
        while (isalnum(l[i]) || l[i] == '_') i++;
        while (l[i] == ' ' || l[i] == '*') i++;
    }
    if (!(isalpha(l[i]) || l[i] == '_')) {
        mal(num, "falta un nombre valido despues del tipo (no puede empezar con numero)");
        return;
    }
    while ((isalnum(l[i]) || l[i] == '_') && j < 49) nombre[j++] = l[i++];
    nombre[j] = '\0';
    while (l[i] == ' ') i++;

    if (l[i] == '(') {                      // es una funcion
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
        return;
    }

    char *igual = strchr(l, '=');           // es una variable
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

// ===== NUEVO  variables: guardar las declaradas y avisar las que no existen =====
// ---------- variables: guardar las que se declaran y avisar de las que no existen ----------
char vars[200][50];
int nvars = 0;

int existe_var(char *nombre) {
    for (int k = 0; k < nvars; k++)
        if (strcmp(vars[k], nombre) == 0) return 1;
    return 0;
}

void agregar_var(char *nombre) {
    if (nvars < 200 && !existe_var(nombre)) strcpy(vars[nvars++], nombre);
}

char *reservadas[] = {"if", "else", "while", "for", "do", "switch", "case", "default", "break",
                      "continue", "return", "sizeof", "struct", "enum", "union", "typedef",
                      "const", "static", "NULL", "EOF", "stdin", "stdout", "stderr", NULL};

int es_reservada(char *p) {
    for (int k = 0; reservadas[k] != NULL; k++)
        if (strcmp(p, reservadas[k]) == 0) return 1;
    return 0;
}

int es_tipo_palabra(char *p) {
    for (int k = 0; tipos[k] != NULL; k++)
        if (strcmp(p, tipos[k]) == 0) return 1;
    return 0;
}

// ayuda: l[i] es una comilla doble ("). Devuelve donde se cierra el texto
int fin_texto(char *l, int i) {
    i++;
    while (l[i] != '\0' && l[i] != '"') {
        if (l[i] == '\\' && l[i + 1] != '\0') i++;
        i++;
    }
    return i;
}

// lee la linea palabra por palabra: guarda los nombres que se declaran
// y avisa cuando se usa un nombre que no existe
void palabras(char *l, int num) {
    char p[50], texto[200];
    int i = 0, prof = 0, nueva = 0;
    int decl = es_tipo(l);                  // la linea empieza con un tipo: int a, b;

    while (l[i] != '\0') {
        char c = l[i];
        if (c == '"') {                     // saltar el texto entre comillas
            i = fin_texto(l, i);
            if (l[i] == '\0') break;
            i++;
            continue;
        }
        if (c == '\'') {                    // saltar un caracter como 'a'
            i = fin_caracter(l, i);
            if (l[i] == '\0') break;
            i++;
            continue;
        }
        if (isdigit(c)) {                   // numeros: 10, 3.14, 0x1F
            while (isalnum(l[i]) || l[i] == '.') i++;
            continue;
        }
        if (c == '(' || c == '[' || c == '{') prof++;
        if (c == ')' || c == ']' || c == '}') prof--;
        if (c == ',' && prof == 0 && decl) nueva = 1;     // en  int a, b;  tambien se declara b

        if (isalpha(c) || c == '_') {
            int j = 0;
            int de_estructura = i > 0 && (l[i - 1] == '.' || (i > 1 && l[i - 1] == '>' && l[i - 2] == '-'));
            while ((isalnum(l[i]) || l[i] == '_') && j < 49) p[j++] = l[i++];
            p[j] = '\0';
            while (isalnum(l[i]) || l[i] == '_') i++;

            if (de_estructura) continue;                  // persona.nombre
            if (es_tipo_palabra(p)) { nueva = 1; continue; }
            if (es_reservada(p)) continue;
            if (nueva) {                                  // viene despues de un tipo: se esta declarando
                agregar_var(p);
                nueva = 0;
                continue;
            }
            int k = i;
            while (l[k] == ' ') k++;
            if (l[k] == '(') continue;                    // es una llamada a funcion
            if (!existe_var(p) && !conocida(p)) {
                sprintf(texto, "posible variable no declarada: '%s'", p);
                aviso(num, texto);
                agregar_var(p);                           // avisar solo una vez
            }
            continue;
        }
        i++;
    }
}

// revisa UNA linea (ya limpia) y dice si esta bien o mal
void revisar_linea(char *l, int num) {
    char texto[400];
    char ultimo = l[strlen(l) - 1];
    char fn[256];
    char *resto;
    if (strncmp(l, "#include", 8) == 0) {
        if ((strchr(l, '<') && strchr(l, '>')) || comillas == 2)
            ok(num, "include bien");
        else
            mal(num, "el include debe ser <x.h> o \"x.h\"");
    }
    // ===== MEJORADO el #define guarda su nombre como conocido =====
    else if (l[0] == '#') {
        if (strncmp(l, "#define", 7) == 0) {    // guardar el nombre del #define como conocido
            char *p = l + 7;
            char nombre[50];
            int j = 0;
            while (*p == ' ') p++;
            while ((isalnum(*p) || *p == '_') && j < 49) nombre[j++] = *p++;
            nombre[j] = '\0';
            agregar_var(nombre);
        }
        ok(num, "directiva correcta");
    }
    else if (empieza(l, "printf")) {
        revisar_llamada(l, num, "printf");
    }
    else if (empieza(l, "scanf")) {
        revisar_llamada(l, num, "scanf");
    }
    else if (l[0] == '{' || l[0] == '}') {
        ok(num, "llave de bloque");
        resto = l + 1;
        while (*resto == ' ') resto++;
        if (*resto != '\0' && strcmp(resto, ";") != 0) revisar_linea(resto, num);   // ej: } else {
    }
    else if (empieza(l, "else") || empieza(l, "do")) {
        int n = (l[0] == 'e') ? 4 : 2;
        resto = l + n;
        while (*resto == ' ') resto++;
        sprintf(texto, "'%s' correcto", (n == 4) ? "else" : "do");
        ok(num, texto);
        if (*resto != '\0') revisar_linea(resto, num);
    }
    else if (empieza(l, "if"))     { revisar_control(l, num, "if"); }
    else if (empieza(l, "while"))  { revisar_control(l, num, "while"); }
    else if (empieza(l, "for"))    { revisar_control(l, num, "for"); }
    else if (empieza(l, "switch")) { revisar_control(l, num, "switch"); }
    else if (empieza(l, "case") || empieza(l, "default")) {
        if (strchr(l, ':') != NULL) ok(num, "etiqueta case/default correcta");
        else mal(num, "falta ':' en el case/default");
    }
    else if (empieza(l, "break") || empieza(l, "continue")) {
        if (ultimo == ';') ok(num, "break/continue correcto");
        else mal(num, "falta ';' despues de break/continue");
    }
    else if (empieza(l, "return")) {
        if (ultimo == ';') ok(num, "return correcto");
        else mal(num, "falta ';' al final del return");
    }
    else if (es_tipo(l)) {
        revisar_declaracion(l, num);
    }
    else if (es_llamada(l, fn)) {
        if (abre != cierra) {
            sprintf(texto, "parentesis sin cerrar en %s(...)", fn);
            mal(num, texto);
        } else if (ultimo != ';') {
            sprintf(texto, "falta ';' despues de %s(...)", fn);
            mal(num, texto);
        } else if (!conocida(fn)) {
            sprintf(texto, "no conozco la funcion '%s' (revisa como la escribiste)", fn);
            mal(num, texto);
        } else {
            sprintf(texto, "llamada a %s correcta", fn);
            ok(num, texto);
        }
    }
    else if (abre != cierra) {
        mal(num, "parentesis sin cerrar");
    }
    else if (ultimo == ';' || ultimo == '{' || ultimo == '}') {
        ok(num, "linea correcta");
    }
    else if (strchr(",(+-*/&|=", ultimo) != NULL) {
        aviso(num, "la sentencia parece seguir en la siguiente linea");
    }
    else {
        mal(num, "falta ';' al final de la linea");
    }
    // ===== NUEVO : revisar las variables de la linea =====
    if (l[0] != '#' && !empieza(l, "case") && !empieza(l, "default"))
        palabras(l, num);                   // avisa si se usa una variable que no existe
}

int main() {
    char ruta[300], linea[256], texto[200];
    char *home = getenv("HOME");               // carpeta personal, ej: /home/maxim
    int num = 0;

    if (home == NULL) {
        printf("No se encontro la variable HOME\n");
        return 1;
    }
    snprintf(ruta, sizeof(ruta), "%s/%s", home, ARCHIVO);   // /home/maxim/Descargas/ejemplo.txt

    FILE *f = fopen(ruta, "r");
    if (f == NULL) {
        printf("No se pudo abrir el archivo: %s\n", ruta);
        return 1;
    }
    printf("Leyendo: %s\n\n", ruta);

    while (fgets(linea, sizeof(linea), f)) {
        num++;
        linea[strcspn(linea, "\r\n")] = '\0';

        int abierta = limpiar(linea);          // quita espacios y comentarios (// y /* */)
        char *l = linea;
        if (*l == '\0') continue;              // linea vacia o solo comentario

        strcpy(actual, l);                     // guardarla para mostrarla si hay error
        abre = 0; cierra = 0; comillas = 0;    // reiniciar los contadores de la linea
        contar(l, num);                        // cuenta ( ) { } y comillas (sin lo que va entre comillas)
        if (abierta) mal(num, "texto sin cerrar (falta la comilla \")");
        else revisar_linea(l, num);
    }
    fclose(f);

    actual[0] = '\0';
    if (en_comentario) mal(num, "comentario /* ... */ sin cerrar");
    for (int k = (nllaves < 100 ? nllaves : 100) - 1; k >= 0; k--) {     // las llaves que quedaron abiertas
        sprintf(texto, "la llave '{' de la linea %d nunca se cierra", pila[k]);
        mal(num, texto);
    }
    if (!hay_main) mal(num, "no se encontro la funcion main");

    //  resumen final 
    printf("\n===== RESUMEN =====\n");
    printf("Lineas leidas: %d\n", num);
    printf("Correctas:     %d\n", total_ok);
    printf("Errores:       %d\n", total_error);
    printf("Avisos:        %d\n", total_aviso);
    if (total_error == 0) printf("\nResultado: el codigo esta bien estructurado\n");
    else printf("\nResultado: corrige los errores y vuelve a revisar\n");
    return total_error == 0 ? 0 : 1;
}