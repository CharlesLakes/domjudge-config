# Executable `cpp-hpp` — el alumno entrega sólo la clase

Compile script para problemas donde el alumno entrega **un header con una
clase** y el `main` de prueba lo pone el problema. El alumno nunca ve el tester.

## Cómo funciona

DOMjudge llama al compile script así, con el cwd en `/compile` (donde están los
archivos enviados):

```
run <binario_destino> <memlimit> <archivos_enviados...>
```

y antes copia **todo el contenido del zip del executable** a `/compile-script/`
dentro del chroot. Por eso el `main.cpp` viaja en el zip y el script lo encuentra
en `$(dirname "$0")`.

El script entonces:

1. Renombra el archivo enviado a `Mivector.hpp` — el nombre fijo que espera el
   `#include` del main. El alumno puede llamarlo como quiera.
2. Copia el `main.cpp` del executable al directorio de compilación.
3. Compila **el main**, no lo que envió el alumno, con los mismos flags que el
   executable `cpp` original más `-I.`.

Casos que maneja: que el alumno ya haya usado el nombre exacto, que mande además
su propio `main.cpp` (se ignora, con aviso), y que separe la clase en `.hpp` +
`.cpp` (el `.cpp` se compila junto al main).

## Adaptarlo a otro problema

Dos cosas en `run`:

```sh
HEADER='Mivector.hpp'     # el nombre del #include del main
MAIN='main.cpp'           # el tester, que va en el zip
```

Y reemplazar `main.cpp` por el tester real. `main.cpp` acá es una plantilla.

## Instalarlo en DOMjudge

1. Empaquetar **con los archivos en la raíz del zip**, no dentro de una carpeta:

   ```sh
   cd demo/executables/cpp-hpp && zip ../cpp-hpp.zip run main.cpp
   ```

2. `Executables` → subir el zip con tipo **compile**.

3. Crear un **lenguaje nuevo** que lo use (no modificar el `cpp` normal, o todos
   los problemas pasan por este wrapper):
   - Compile script: el executable recién subido.
   - **Extensiones: `hpp`** ← sin esto DOMjudge rechaza el envío antes de
     compilar, porque no reconoce la extensión del archivo.
   - `Allow judge`: sí. `Time factor`: 1.

4. En el contest, habilitar ese lenguaje. Conviene dejar el `cpp` normal
   deshabilitado en los problemas que usan este esquema, para que nadie entregue
   un `.cpp` con su propio main.

## Ojo con lo que se filtra

Los errores de compilación se le muestran al alumno, y `g++` imprime la línea de
código del error. Si el error está en el `main.cpp`, ve ese fragmento del tester.
Para evitarlo, agregar `-fno-diagnostics-show-caret` al `g++` del script; el
costo es que también pierde esa línea de contexto en los errores de su propio
header.
