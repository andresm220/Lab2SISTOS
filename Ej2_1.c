#include <stdio.h>
#include <time.h>

int main(void){
	clock_t start,end;

	start= clock();

	volatile int sink = 0;
	for(int i = 0; i < 1000000;i++){sink += i;}
	for(int i = 0; i < 1000000; i++){ sink += i;}
	for(int i = 0; i < 1000000; i ++){ sink += i;}

	end = clock();
	double diff_ticks = (double)(end - start);
	printf("Ticks: %f\n", diff_ticks);

	return 0;
} 
