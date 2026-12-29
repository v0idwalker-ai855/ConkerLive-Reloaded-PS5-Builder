# ConkerLive-Reloaded-PS5-Builder

Crea **Conker: Live & Reloaded** (el juego de 2005 para la Xbox original) como título homebrew nativo de PS5 a partir de **tu propia imagen de disco**.
Eliges las opciones en el PC y se crea una carpeta **PPSA91989** completa, lista para pasar a la consola.

*[Read in English](README.md)*

![Página de archivos](docs/screenshots/files.png)

> **Estado: inicial.** La versión 0.1.0 arranca y se juega en una PS5 con firmware 14.23. Todavía no llega a 120 imágenes por segundo constantes con
> la calidad máxima: si no va fluido, elige 60 o una calidad más baja. Si informas de un fallo, adjunta el registro.

> **Novedades de la 0.1.2**
> - El agua vuelve a verse: ríos y charcas podían quedar invisibles, y también algunas partículas
> - Las partidas y los ajustes se guardan fuera de la carpeta del juego, así que una actualización ya no los borra
>
> **Novedades de la 0.1.1**
> - La imagen y la música de la pantalla de inicio de la PS5 salen de tu propio disco: el builder las saca de él en tu PC
> - Una pequeña red neuronal incluida en el builder redibuja la imagen para 4K ([Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN)). No se envía nada a internet
> - Las esperas del controlador gráfico ya no ocupan el procesador (de [PS5SX2](https://github.com/Swordpdf/PS5SX2))

## Qué es

- **Es un programa de Windows, no el juego.** Le das tu imagen de disco y crea en tu PC un título de PS5.
- **No es un emulador.** El código de Xbox del juego se traduce a C++ y se compila para el procesador de la PS5. Los gráficos se dibujan con Vulkan,
  hasta 4K y 120 imágenes por segundo.
- **No es una descarga del juego.** Sin tu propio disco no hay nada que jugar.

## Sin archivos del juego y sin afiliación

Es un proyecto de fans no oficial y sin fines comerciales. **No está afiliado, respaldado ni relacionado con Microsoft, Rare, Sony ni ningún otro
titular de derechos.**

- Solo compartimos código. **No se incluye código del juego, gráficos, sonido, imagen de disco, firmware ni claves.**
- **Necesitas tu propia copia del juego.** El builder lee la imagen en tu PC y no la modifica. No la pidas aquí.
- La carpeta que crea contiene tu copia. Es para tu uso: **no la compartas**, ni tampoco su `eboot.bin`.

Lee [LEGAL.md](LEGAL.md) antes de usar o compartir el proyecto. El icono y el fondo son dibujos originales de una castaña.

## Qué necesitas

- Windows 10 u 11 de 64 bits, con unos 12 GB libres. Mejor con 8 GB de memoria o más.
- Tu propio **Conker: Live & Reloaded para la Xbox original, edición europea**, en un archivo `.iso`. Otras ediciones aún no funcionan.
- Una PS5 con homebrew que admita títulos nativos, con [ShadowMountPlus](https://github.com/drakmor/shadowMountPlus). Probado en FW 14.23.

## Paso a paso

1. En **[Releases](https://github.com/v0idwalker-ai855/ConkerLive-Reloaded-PS5-Builder/releases)** descarga el ZIP **ConkerLive-Reloaded-PS5-Builder**, no los archivos "Source code". Extrae **todo** y
   deja la carpeta `toolchain` junto al programa.
2. Vuelca tu propio disco a un archivo `.iso`.
3. Abre **ConkerLive-Reloaded-PS5-Builder.exe**, arrastra el `.iso` y elige la carpeta de destino.
4. Pasa por las páginas de opciones y pulsa **Crear carpeta para PS5**. Tarda varios minutos.
5. Copia la carpeta **PPSA91989** completa a **/data/homebrew/** de la PS5 por FTP, con FileZilla por ejemplo.
6. Móntala con ShadowMountPlus. El juego aparece en la pantalla de inicio.

Primero se abre la pantalla de ajustes. Durante la partida, pulsa **L3 + R3** para abrirla de nuevo.

**Para actualizar** un título que ya tienes, vuelve a crear la carpeta y cambia solo `eboot.bin` y `sce_sys`. Desde la versión 0.1.2, tus ajustes y
partidas están en `/data/ConkerLive-Reloaded` de la consola, fuera de la carpeta del juego: también puedes borrar la carpeta antes de copiar la nueva.

**Si vienes de la 0.1.0 o la 0.1.1:** no borres la carpeta vieja. Reemplaza esos archivos dentro de ella y abre el juego una vez: él mismo copia tus
partidas desde `userdata`.

![Página de gráficos](docs/screenshots/graphics.png)

## Opciones

| Opción | Qué hace |
| --- | --- |
| Calidad | Ajusta juntos la resolución, MSAA, SMAA y el filtro anisotrópico |
| Imágenes por segundo | 30 como en Xbox, 60 o 120. Las imágenes intermedias se dibujan con la escena 3D real |
| Fluidez constante | La resolución del 3D baja sola en las escenas pesadas y vuelve a subir después |
| Nitidez | Al 100 % de inicio |
| Botones | Se pueden cambiar todos. El juego muestra los botones de PlayStation |
| Cuadrado golpea directamente | Un botón saca la sartén o el bate, golpea y lo guarda. Desactivado, como en Xbox: son dos botones |
| Idioma del juego | El de la consola, o el que elijas |

## Problemas

| Qué pasa | Qué probar |
| --- | --- |
| El builder no acepta el disco | De momento solo funciona la edición europea |
| La creación se detiene | Comprueba el espacio libre y que extrajiste todo el ZIP. Mira `%LOCALAPPDATA%\ConkerLive-Reloaded-PS5-Builder\last-build.log` |
| El juego se cierra en la PS5 | Informa con `logs/console.log` y `logs/startup.log` |
| Va lento o a tirones | Elige 60 imágenes por segundo o una calidad más baja, e informa con `logs/console.log` |

Abre un **issue** e indica el firmware de tu consola. Nunca adjuntes la imagen de disco, el `eboot.bin` ni otros archivos del juego.

## Créditos

**Este proyecto se basa en [Live & Recompiled](https://github.com/Mabec-games/live-and-recompiled) de Mabec-games**, que hace lo más difícil: el
traductor, el entorno de Xbox y el dibujado. La idea del builder para PC, el arranque nativo y el empaquetado vienen de
[TheSimpsonsGame-PS5-Builder](https://github.com/LoZazaMastro/TheSimpsonsGame-PS5-Builder) de LoZazaMastro. ¡Gracias! La lista completa está en
[CREDITS.md](CREDITS.md).

## Licencia

[GPL-3.0](LICENSE). Las partes de otros autores conservan su licencia. Sin garantía.
