# Executable `cpp-hpp`

El alumno envía **un solo archivo**, el `.hpp` con su clase. El `main.cpp` de
prueba va en esta misma carpeta y se sube dentro del zip del executable; el
alumno no lo ve.

DOMjudge copia el contenido del zip a `/compile-script/` dentro del chroot, así
que el script lo lee de ahí. El envío se renombra a `Mivector.hpp`, que es el
nombre del `#include` del main.

Empaquetar con los archivos en la raíz del zip:

```sh
zip cpp-hpp.zip run main.cpp
```

Se sube en `Executables` con tipo **compile**, y el lenguaje que lo use tiene que
tener `hpp` entre sus extensiones.
