#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <semaphore.h>
#include <fcntl.h>
#include <time.h>
#include <sys/wait.h>
#include <math.h>
#include <sys/mman.h>
#include <pthread.h>

// semaforos

static int size = 64;
static int protection = PROT_READ | PROT_WRITE;
static int visibility = MAP_ANONYMOUS | MAP_SHARED;

static const char vaila[] = "updateDoneS"; // nome do sinal para fazer updates em uma coluna da matrix
sem_t *updateDone = NULL;

static const char memoria[] = "useMemS"; // nome do sinal do uso da memoria partilhada
sem_t *useMem = NULL;

static const char jobDone[] = "doneS"; // nome do final de trabalho dos processos
sem_t *done = NULL;

// funçoes 27

void signalHandler(int signal);
int randNumb(int max);
void updateColum();
void sendUpdate();
bool checkTotal();
void totalPecas();
void printMem();
void funcSendToMem();
bool checkPossibleFit(int waste);
void printMatrix();
void printVector();
bool checkNoPlate();
void ajrBase(int colum);
bool checkVector();
void ajrBaseVector(int index);
void resetMatrix();
void doWastePostVector();
void doMatrix();
void doVector();
void doVectorSingle();
void ajr();
void ajrADV();
void createSharedMemory(int **mxM);
void setDefaultValues();
bool readFile(char *name);
void doTheReading();
void printValues();

// global variables

int *n_m_maxC = NULL;
int *compPecas = NULL;
int *qtddPecas = NULL;

int n = 0, m = 0, maxC = 0;
int procs = 10, mode = 1, iteration = 20000; // default values

// global only for child

time_t timer = 20; // default timer seconds
time_t startTime = 0;
time_t endTime = 0;
time_t pStart = 0;

// atençao !!! as varaveis a baixo sao globais para minimizar o codigo e facilitar leitura e compreençao, sao apenas iniciadas nos processos,
// logo tem valores unicos entre processos
bool update;
int **matrix = NULL;		 // matrix local do processo
int *vector = NULL;			 // vetor local do processo
int *wastePostVector = NULL; //[0->n] -> desperdicio das colunas [n+1] -> soma do desperdicio total(matrix*vetor+placas_extras), vetor com os calculos de desperdicio

// shared memory

time_t *lastUpdate = NULL; // tempo que levou para a ultima atualizaçao da memoria
int **matrixMem = NULL;	   // matrix q esta guardada na memoria
int *vectorMem = NULL;	   // vetor soluçao que esta guardado na memoria
int *wasteMem = NULL;	   //[0->n] -> desperdicio das colunas [n+1] -> soma do desperdicio total(matrix*vetor+placas_extras), vetor com os calculos de desperdicio
int *cPids = NULL;		   // array auxiliar para facilitar acesso aos pids
int *pInfo = NULL;		   //[0] -> numero de processos ja criados [1]-> numero de processos q tem q atualizas 1 coluna
int *iterations = NULL;	   //[0] -> max iterations [1]-> current iterations [2]-> iteration of last update of memori

/**
 * @brief lida com o sinal
 *
 * @param signal
 */
void signalHandler(int signal)
{
	update = true;
	printf("\n PID: %d received", getpid());
	updateColum();
	update = false;
	sem_post(updateDone);
}

/**
 * @brief escolhe um numero entre 0 e max incluido
 *
 * @param max maximo
 * @return int numero entre 0 e max
 */
int randNumb(int max)
{
	int numb = rand() % (max + 1);
	return numb;
}

/**
 * @brief escolhe uma coluna aleatoria da matrix que esta em memoria e insere essa coluna na memoria local do processo
 *
 */
void updateColum()
{
	int columNumb = randNumb(n - 1);
	for (int i = 0; i < m; i++)
	{
		matrix[i][columNumb] = matrixMem[i][columNumb];
	}
	printf("\nPid: %d Just updated his colum.\n", getpid());
}

/**
 * @brief funçao auxiliar que envia um sinal aos outros processos para informar q a matrix foi atualizada
 *
 */
void sendUpdate()
{
	pInfo[1] = pInfo[0] - 1;
	for (int df = 0; df < pInfo[0]; df++)
	{
		if (cPids[df] != getpid())
		{
			int x = 0;
			x = kill(cPids[df], SIGINT);
			if (x == 0)
			{
				printf("\nSend to %d by %d\n", cPids[df], getpid());
			}
			if (x != 0)
			{
				printf("\nErro trying send to %d by %d\n", cPids[df], getpid());
			}
			sem_wait(updateDone);
		}
	}
	pInfo[1] = 0;
}

/**
 * @brief compara o numero total de peças entre a matrix da memoria a matrix do processo
 *
 * @return true a matrix do processo tiver menos peças
 * @return false a matrix da memoria tiver menos peças
 */
bool checkTotal()
{
	int totalMem = 0;
	int total = 0;
	for (int x = 0; x < m; x++)
	{
		for (int y = 0; y < n; y++)
		{
			total = total + (vector[y] * matrix[x][y]);
			totalMem = totalMem + (vectorMem[y] * matrixMem[x][y]);
		}
	}
	if (total < totalMem || totalMem == 0)
	{
		return true;
	}
	else
	{
		return false;
	}
}

/**
 * @brief calcula e mostra o total de peças, vetor x matrix
 *
 */
void totalPecas()
{
	for (int x = 0; x < m; x++)
	{
		int total = 0;
		for (int y = 0; y < n; y++)
		{
			total = total + (vectorMem[y] * matrixMem[x][y]);
		}
		printf("\nTotal pecas %d: %d ", x, total);
	}
	printf("\n");
}

/**
 * @brief faz print a todos valores que estao na memoria partilhada
 *
 */
void printMem()
{
	printf("\nMatrix: \n");
	for (int x = 0; x < m; x++)
	{
		for (int y = 0; y < n; y++)
		{
			printf("%d ", matrixMem[x][y]);
		}
		printf("\n");
	}
	printf("\nVector: \n");
	for (int u = 0; u < n; u++)
	{
		printf("v%d: %d ", u, vectorMem[u]);
	}
	printf("\nWaste per colum: \n");
	for (int u = 0; u < n; u++)
	{
		printf("w%d: %d ", u, wasteMem[u]);
	}
	totalPecas();
	printf("\nFinal Waste (total_waste + excess_plates): %d \n", wasteMem[n]);
	printf("\nIterations: Solution at %d, total %d out of %d maximum\n", iterations[2], iterations[1], iterations[0]);
	printf("\nTime to find solution: %d seconds \n", (int)lastUpdate[0]);
}

/**
 * @brief funçao utilizada para verificar e reescrever os valores que estao em memoria partilhada, e enviar sinais no modo ajrADV
 *
 */
void funcSendToMem()
{
	int semVal;
	sem_getvalue(useMem, &semVal);
	if (semVal == 1 && !update)
	{
		sem_wait(useMem);
		if (wastePostVector[n] < wasteMem[n] && checkTotal())
		{
			iterations[2] = iterations[1];
			for (int x = 0; x < m; x++)
			{
				for (int y = 0; y < n; y++)
				{
					matrixMem[x][y] = matrix[x][y];
				}
			}
			for (int u = 0; u < n + 1; u++)
			{
				if (u < n)
				{
					vectorMem[u] = vector[u];
				}
				wasteMem[u] = wastePostVector[u];
			}
			if (wastePostVector[n] == 0)
			{
				wasteMem[n] = 0; // para resolver um problema em que da print ao waste como -0
			}
			time_t here = time(NULL);
			lastUpdate[0] = here - pStart; // para saber o tempo q demorou pra obter a soluçao
			printf("\n\nPPID: %d  Has successfully updated shared memory\n", getpid());
			if (mode == 2)
			{
				printf("\nSend updates... \n");
				sendUpdate();
				printf("\nUpdates done... \n");
			}
			// printMem(); // se quiser ver todas as vezes q a memoria foi alterada
		}
		//printf("\n Released memory \n");
		sem_post(useMem);
	}
}

/**
 * @brief ve se o waste da coluna é maior do que o comprimento de cada placa, se for verdade refaz a coluna
 * minimiza o waste por coluna, entre 0 e o valor da placa mais pequena
 *
 * @param waste waste da coluna
 * @return true se for possivel colocar mais uma placa
 * @return false se o waste ja for o minimo
 */
bool checkPossibleFit(int waste)
{
	for (int k = 0; k < m; k++)
	{
		if (waste >= compPecas[k])
		{
			return true;
		}
	}
	return false;
}

/**
 * @brief faz print da matrix do processo que a chamar
 *
 */
void printMatrix()
{
	printf("\n Matrix \n");
	for (int x = 0; x < m; x++)
	{
		for (int y = 0; y < n; y++)
		{
			printf("%d ", matrix[x][y]);
		}
		printf("\n");
	}
}

/**
 * @brief faz print do vetor do processo que a chamar
 *
 */
void printVector()
{
	printf("Vector: \n");
	for (int u = 0; u < n; u++)
	{
		printf("v%d: %d ", u, vector[u]);
	}
	printf("\n");
}

/**
 * @brief verifica se alguma linha esta completamente vazia
 *
 * @return true se a linha tiver vazia
 * @return false se a linha tiver pelo menos 1 placa
 */
bool checkNoPlate()
{
	for (int x = 0; x < m; x++)
	{
		int lineMt = 0;
		for (int y = 0; y < n; y++)
		{
			lineMt = lineMt + matrix[x][y];
		}
		if (lineMt == 0)
		{
			return true;
		}
	}
	return false;
}

/**
 * @brief algoritmo base do ajr, gera uma coluna aleatoria para uma matrix
 *
 * @param colum qual a coluna a que vai ser aplicada o algoritmo
 */
void ajrBase(int colum)
{
	int wasteCal = maxC;
	do // a funçao checkPossibleFit() nao faz parte do projeto, mas tenta minimizar o waste por coluna,
	{  // se a dimensao da matrix for muito superior em comparaçao com o tamanho de peças, ira dar matrix's com muito waste
		wasteCal = maxC;
		for (int g = 0; g < m; g++)
		{
			// quantas placas cabem
			int c1 = 0, c2 = 0;
			c1 = (int)floor(wasteCal / compPecas[g]);
			// 0 a n quantas vamos por ?
			c2 = randNumb(c1);
			// trocar os resultados da matrix e calcular o waste
			wasteCal = wasteCal - (c2 * compPecas[g]);
			matrix[g][colum] = c2;
			// printf("m: %d c1: %d c2: %d wasteCal: %d \n", compPecas[g], c1, c2, wasteCal); // mostra os calculos e resultado da coluna
		}
	} while (/*checkPossibleFit(wasteCal) ||*/ wasteCal == maxC);
}

/**
 * @brief verifica se o vetor é valido, se cumpre a quantidade minima de peças
 *
 * @return true se o numero de peças for maior/igual ao valor minimo
 * @return false se o numero de peças for menor ao valor minimo
 */
bool checkVector()
{
	for (int x = 0; x < m; x++)
	{
		int total = 0;
		for (int y = 0; y < n; y++)
		{
			total = total + (vector[y] * matrix[x][y]);
		}
		if (total < qtddPecas[x])
		{
			return false;
		}
	}
	return true;
}

/**
 * @brief escolhe qual é o valor maximo que cada possiçao do vetor pode ter, q é igual a maior quantidade de peças pedidas
 * e faz um valor aleatorio de 0 a max e mete numa posiçao do vetor
 *
 * @param index indice do vetor em que se vai inserir o numero aleatorio
 */
void ajrBaseVector(int index)
{
	int qtddMax = 0;
	// o valor maximo possivel do vetor e igual ao valor mais alto de pecas pedidas
	for (int y = 0; y < m; y++)
	{
		if (qtddMax <= qtddPecas[y])
		{
			qtddMax = qtddPecas[y];
		}
	}
	vector[index] = randNumb(qtddMax);
}

/**
 * @brief poe a matrix a zeros, para evitar valores lixo
 *
 */
void resetMatrix()
{
	for (int x = 0; x < m; x++)
	{
		for (int y = 0; y < n; y++)
		{
			matrix[x][y] = 0;
		}
	}
}

/**
 * @brief calcula o waste por coluna e total, incluindo multiplicaçao pelo vetor
 *
 */
void doWastePostVector()
{
	int arrPw[m];
	wastePostVector[n] = 0;
	for (int y = 0; y < n; y++)
	{
		wastePostVector[y] = 0;
		wastePostVector[y] = (maxC * vector[y]);
	}
	for (int x = 0; x < m; x++)
	{
		arrPw[x] = 0;
		for (int y = 0; y < n; y++)
		{
			wastePostVector[y] = wastePostVector[y] - (matrix[x][y] * compPecas[x] * vector[y]);
			arrPw[x] = arrPw[x] + (matrix[x][y] * vector[y]); // total de pecas
		}
	}
	for (int y = 0; y < n; y++)
	{
		wastePostVector[n] = wastePostVector[n] + wastePostVector[y];
	}
	for (int i = 0; i < m; i++)
	{
		arrPw[i] = (arrPw[i] - qtddPecas[i]) * compPecas[i]; // (total - nesseçario) * comprimeto -> desperdicio por peçasa mais
		wastePostVector[n] = wastePostVector[n] + arrPw[i];	 // adicionar ao waste total o desperdicio de peças a mais
	}
}

/**
 * @brief gera uma matrix aleatoria usando ajrBase(), uma coluna de cada vez
 *
 */
void doMatrix()
{
	do
	{
		resetMatrix();
		for (int fd = 0; fd < n; fd++)
		{
			ajrBase(fd);
		}
	} while (checkNoPlate());
}

/**
 * @brief gera um vetor aleatorio
 *
 */
void doVector()
{
	do
	{
		for (int u = 0; u < n; u++)
		{
			ajrBaseVector(u);
		}
	} while (!checkVector());
}

/**
 * @brief escolhe uma possisao aleatoria do vetor, e depois um valor aleatorio para essa posiçao
 *
 */
void doVectorSingle()
{
	do
	{
		int choice = randNumb(n - 1);
		ajrBaseVector(choice);
	} while (!checkVector());
}

/**
 * @brief implementaçao do algoritmo ajrBase
 *
 */
void ajr()
{
	srand(getpid());

	// variaveis locais

	pStart = time(NULL);
	startTime = time(NULL);
	endTime = startTime + timer;

	update = false;

	int v[n];
	vector = v;

	int wv[n + 1];
	wastePostVector = wv;

	int mx[m][n];
	int *mx2[m];
	for (int i = 0; i < m; i++)
	{
		mx2[i] = mx[i];
	}
	matrix = mx2;

	// random matrix
	doMatrix();

	// vector
	doVector();

	// Waste Post Vector
	doWastePostVector();

	// enviar para memoria partilhada
	funcSendToMem();
	// ciclo infinito
	while (startTime < endTime && iterations[1] < iterations[0])
	{
		int choice = randNumb(9);
		if (choice < 2)
		{
			doMatrix();
			doVector();
		}
		else
		{
			doVectorSingle();
		}
		// printMatrix(); // nao é usado
		doWastePostVector();
		funcSendToMem();
		iterations[1]++;
		startTime = time(NULL);
	}
	exit(0);
}

/**
 * @brief implementaçao do algoritmo ajr avançado
 *
 */
void ajrADV()
{
	cPids[pInfo[0]++] = getpid(); // array auxiliar para facilitar obter os PIDS

	sleep(1); // gararante q todos os processos iniciam

	srand(getpid());

	// variaveis locais

	update = false;

	pStart = time(NULL);
	startTime = time(NULL);
	endTime = startTime + timer;

	int v[n];
	vector = v;

	int wv[n + 1];
	wastePostVector = wv;

	int mx[m][n];
	int *mx2[m];
	for (int i = 0; i < m; i++)
	{
		mx2[i] = mx[i];
	}
	matrix = mx2;

	// random matrix
	doMatrix();

	// vector
	doVector();

	// Waste Post Vector
	doWastePostVector();

	// ciclo infinito
	while (startTime < endTime && iterations[1] < iterations[0])
	{
		if (!update && pInfo[1] == 0 && pInfo[0] == procs)
		{
			int choice = randNumb(9);
			if (choice < 2)
			{
				doMatrix();
				doVector();
			}
			else
			{
				doVectorSingle();
			}
			doWastePostVector();
			if (!update && pInfo[1] == 0)
			{
				funcSendToMem();
			}
			iterations[1]++;
		}
		startTime = time(NULL);
	}
	exit(0);
}

/**
 * @brief inicializa as variaveis que sao memoria partilhada
 *
 * @param mxM array auxiliar para a matrix
 */
void createSharedMemory(int **mxM)
{

	int(*matrixM)[m * n] = (int(*)[m * n]) mmap(NULL, size, protection, visibility, 0, 0);
	for (int i = 0; i < m; i++)
	{
		mxM[i] = matrixM[i];
	}
	matrixMem = mxM;

	lastUpdate = mmap(NULL, 1 * (sizeof(int)), protection, visibility, 0, 0);

	vectorMem = mmap(NULL, n * (sizeof(int)), protection, visibility, 0, 0);

	wasteMem = mmap(NULL, (n + 1) * (sizeof(int)), protection, visibility, 0, 0);
	wasteMem[n] = 9999;

	cPids = mmap(NULL, procs * (sizeof(int)), protection, visibility, 0, 0);

	iterations = mmap(NULL, 3 * (sizeof(int)), protection, visibility, 0, 0); //[0] -> max iterations [1]-> current iterations
	iterations[0] = iteration;												  // max iterations
	iterations[1] = 0;														  // current iteration
	iterations[2] = 0;														  // iteration at laste memori update

	if (mode == 2)
	{
		pInfo = mmap(NULL, 2 * (sizeof(int)), protection, visibility, 0, 0); //[0] -> numero de processos ja criados [1]-> numero de processos q tem q atualizas 1 coluna,
		pInfo[0] = 0;														 // numero de processos ja criados
		pInfo[1] = 0;														 // numero de processos q tem q atualizas 1 coluna,
	}
}

/**
 * @brief valores a usar caso nao haja nenhuma matrix pra se ler
 *
 */
void setDefaultValues()
{
	static int arr1[] = {3, 3, 9};
	n_m_maxC = arr1;
	n = arr1[0];
	m = arr1[1];
	maxC = arr1[2];

	static int arr2[] = {2.0, 3.0, 4.0};
	compPecas = arr2;

	static int arr3[] = {20, 10, 20};
	qtddPecas = arr3;
}

/**
 * @brief le um ficheiro e mete a sua informaçao em arrays e depois variaveis
 *
 * @param name nome do ficheiro (tem que incluir extençao!!)
 * @return true se leu um ficheiro com sucesso
 * @return false se nao conseguiu ler um ficheiro
 */
bool readFile(char *name)
{
	const int maxSize = 64;
	const int maxLines = 5;

	int i = 0;
	int content[maxSize * maxLines];

	FILE *myFile = fopen(name, "r");
	if (myFile == NULL)
	{
		setDefaultValues();
		return false;
	}
	else
	{
		while (fscanf(myFile, "%d", &content[i]) != EOF)
		{
			i++;
		}
		fclose(myFile);

		content[i] = '\0';

		n = content[0];
		m = content[1];
		maxC = content[2];

		int *arr2 = (int *)calloc(m, sizeof(int));
		int *arr3 = (int *)calloc(m, sizeof(int));

		for (int c = 0; c < m; c++)
		{
			arr2[c] = content[c + 3];
			arr3[c] = content[c + 3 + m];
		}
		qtddPecas = arr3;
		compPecas = arr2;
	}
	return true;
}

/**
 * @brief funçao que vai receber os unputs do utilizador e vai processalos
 *
 */
void doTheReading()
{
	bool result = false;
	char name[69];

	// file name
	printf("\nWhat is the file you want to use? \nExample: filename.txt \nName: ");
	scanf("%s", name);

	// read file
	result = readFile(name);
	if (!result)
	{
		printf("\nFile not found!! Using default values.\n");
		sleep(1);
	}
	else
	{
		printValues();
	}

	char modeC[69];
	// algorithm choice default ajrBase
	printf("\nWhat is the algorithm you want to use? \nAvailable: ajrB(default), ajrADV \nChoice: ");
	scanf("%s", modeC);

	if (strcmp("ajrB", modeC) == 0)
	{
		mode = 1;
	}
	if (strcmp("ajrADV", modeC) == 0)
	{
		mode = 2;
	}

	int var1 = 0, var2 = 0, var3 = 0;

	// run time
	printf("\nHow long do you want the program to run? \nType amount in seconds ! \nDefault: 20s \nAmount: ");
	scanf("%d", &var1);
	if (var1 > 0)
	{
		timer = var1;
	}

	// processors
	printf("\nHow many processes do you want to use? \nDefault: 10 \nAmount: ");
	scanf("%d", &var2);
	if (var2 > 0)
	{
		procs = var2;
	}

	printf("\nMaximum number of iterations? \n-1 -> unlimited\n0 -> default(20000)\n>0 -> user defined\nAmount: ");
	scanf("%d", &var3);
	if (var3 == -1)
	{
		iteration = 2147483440;
	}
	if (var3 == 0)
	{
		iteration = 20000;
	}
	if (var3 > 0)
	{
		iteration = var3;
	}
}

/**
 * @brief mostra os valores lidos do filheiro
 *
 */
void printValues()
{
	printf("\nm: %d n: %d maxC: %d \n", m, n, maxC);
	for (int i = 0; i < m; i++)
	{
		printf("compPecas[%d]: %d \n", i, compPecas[i]);
	}
	for (int i = 0; i < m; i++)
	{
		printf("qtddPecas[%d]: %d \n", i, qtddPecas[i]);
	}
}

int main()
{

	// ler ficheiro
	doTheReading();

	// shared memory
	int *mxM[m];
	createSharedMemory(mxM);

	// local timer to kill processes
	bool killthem = false;
	time_t timer2 = timer + 2; // seconds
	time_t startTime2 = time(NULL);
	time_t endTime2 = startTime2 + timer2;

	printf("\nCreating processes...\n");
	printf("\nWe are working please wait ~ %d seconds...\n", (int)timer);

	// criar semaforos e sinais
	signal(SIGINT, signalHandler);

	sem_unlink(vaila);
	updateDone = sem_open(vaila, O_CREAT, 0644, 1);
	sem_unlink(memoria);
	useMem = sem_open(memoria, O_CREAT, 0644, 1);
	sem_unlink(jobDone);
	done = sem_open(jobDone, O_CREAT, 0644, 0);

	// processos
	int pids[procs];
	for (int j = 0; j < procs; j++)
	{
		pids[j] = fork();
		if (pids[j] == 0)
		{
			if (mode == 1)
			{
				ajr();
			}
			if (mode == 2)
			{
				ajrADV();
			}
		}
	}

	// espera para matar processos
	while (!killthem)
	{
		if (startTime2 > endTime2 || iterations[1] > iterations[0])
		{
			killthem = true;
			sem_post(done);
		}
		startTime2 = time(NULL);
	}

	//  matar processos
	sem_wait(done);
	for (int j = 0; j < procs; j++)
	{
		kill(pids[j], SIGKILL);
	}

	// print do resultado final
	printf("\n\n\n\n|||||||||||||||||Result|||||||||||||||||\n");
	printMem();
	printf("\n|||||||||||||||||Result|||||||||||||||||\n\n\n\n");

	sem_close(useMem);
	sem_close(done);
	sem_close(updateDone);
	return (EXIT_SUCCESS);
}
