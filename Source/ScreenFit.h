#pragma once

// Comprueba si la ventana de FL que contiene el plugin se sale de la zona útil del monitor (Windows).
// Devuelve cuántos píxeles de pantalla sobresale por la derecha y por abajo, y cuántos píxeles
// de pantalla ocupa cada unidad del plugin (escala real: DPI de Windows × escala de la interfaz).
namespace ScreenFit
{
    struct Result { int overRight = 0, overBottom = 0; double pxPerUnit = 1.0; bool valid = false; };
    Result check (void* nativeHandle, int editorWidthUnits);
    // Si la ventana del plugin es una ventana propia (no la principal de FL) y se sale del área útil,
    // la sube/mueve hasta donde quepa. Devuelve true si la movió.
    bool moveIntoWorkArea (void* nativeHandle);
}
