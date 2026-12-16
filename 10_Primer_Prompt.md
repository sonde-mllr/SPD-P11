# Primer prompt en Deepseek

> Archivos adjuntos:
>   - SPD_P11_present_V12_40.pdf 
>   - SPD P11 IA normas para buena presentacion y matriz evaluacion.pdf

Tenemos que hacer una presentación respecto al código paralelizable en el pdf SPD_P11_present_V12_40 . Ten en cuenta todos los aspectos importantes. El trabajo lo vamos a realizar entre dos. Según el pdf SPD P11 IA normas lo vamos a dividir de la siguiente manera.

Céntrate en lo siguiente:

## VECTOR V 12:40
    Vamos a trabajar con una versión simplificada de una aplicación real que se usa como benchmark en
    aplicaciones científicas y de multiprocesadores: la resolución de la ecuación del calor. El calor se transmite de los
    puntos calientes hacia los fríos, y la solución de la ecuación de Fourier se puede aproximar así: asignar a la
    temperatura de cada punto, cierta media aritmética de la temperatura de los vecinos. Para ello, seguir estos pasos.
    Inicializar el vector con valores random por ej. entre 1 y N. Se trata simplemente de computar:
        1) Para cada elemento k de un vector v, calcule la media aritmética ponderada así: 0.5* v[k] +0.25* v[k+1] +0.25* v[k-1].
        2) Después, lo almacene en el elemento k de otro vector v2.
        3) El proceso anterior se ha de iterar N_ITER veces , donde N_ITER es el tiempo discretizado. En cada iteración se puede reaprovechar los dos vectores v, v2 (conmutando su papel).
    Recuerde que no es necesario implementar casos especiales para los bordes del vector: simplemente dejar tales valores fijos (sin computar nada para ellos; es como si su temperatura fuera siempre constante).
    Y es interesante probar con elementos tipo int32 y double.

## MATRIZ: V 12:40
    Realizar lo mismo para una matriz NxN. Es decir, seguir estos pasos. Inicializar la matriz con valores random por ej. entre 1 y N. Se trata simplemente de computar:
        1) Para cada elemento i,j de una matriz m, calcule la media aritmética ponderada así: 0.2* m[i][j] +0.2* m[i-1][j] +0.2* m[i+1][j] +0.2* m[i][j-1] +0.2* m[i][j+1] (por sencillez, aquí el peso es el mismo para todo elemento).
        2) Después, lo almacene en el elemento i,j de otra matriz m2.
        3) El proceso anterior se ha de iterar N_ITER veces , donde N_ITER es el tiempo discretizado. En cada iteración se puede reaprovechar las dos matrices m, m2 (conmutando su papel).
    Recuerde que no es necesario implementar casos especiales para los bordes de la matriz: simplemente dejar tales valores fijos (sin computar nada para ellos; es como si su temperatura fuera siempre constante).
    Y es interesante probar con elementos tipo int32 y double.

## VARIANTES:
    Se aconseja realizar variantes de las aplicaciones anteriores, para ir entendiendo el código y los resultados. Por ejemplo:
    Versión secuencial: sin OpenMP ni MPI.
    Versión OpenMP con un número variable de hilos pOMP, de 1 (versión secuencial) al máximo que admita la máquina
    (Si estos fueran muchos, reducir el conjunto de hilos probados, p ej a 1,2,3,4,8,16,32,64).
    Versión MPI con un número variable de procesos pMPI, de 1 (versión secuencial) al máximo que admita la máquina
    (idem si fueran muchos).
    Versión OpenMP+MPI, donde además de ejecución paralela en MPI, se lance un número de hilos pOMP usando
    OpenMP. En total, sería una aceleración máxima ideal de: pMPI* pOMP