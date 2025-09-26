compilar com:
gcc -o proj proj.c -lm -pthread

nota:
no metodo ajrBase() no ciclo while() existe um metodo checkPossibleFit(wasteCal) que esta comentado,
a razao é: 
este metodo funciona mas nao faz parte do enunciado do projeto, 
mas o seu objetivo é minimizar o desperdicio, preenchendo sempre o padrao o maximo possivel, 
mas se a matrix e o numero de placas for muito desproporsional ira causar o aumento do desperdicio por exesso de placas.

Para mais informaçoes consultar a documentaçao em proj.c