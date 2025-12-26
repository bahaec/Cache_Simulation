#include <stdio.h>
#include <stdlib.h>
#include <getopt.h>
#include <string.h>
#include <errno.h>
#include <stdbool.h>

#define GRAPH_SIZE 20000
#define MAX_NEIGHBOURS GRAPH_SIZE

FILE *file ;

typedef struct Node {
    int value;
    struct Node* neighbours[MAX_NEIGHBOURS];
    int neighbourCount;
    bool visited;
} Node;

typedef struct Queue {
    Node* nodes[GRAPH_SIZE];
    int front;
    int rear;
} Queue;

void initializeQueue(Queue* q) {
    fprintf(file, "W,%u,0\n",&q->front);
    fprintf(file, "W,%u,0\n",&q->rear);
    q->front = 0;
    q->rear = 0;
}

void enqueue(Queue* q, Node* node) {
    fprintf(file, "R,%u\n",&q->rear);
    if (q->rear < GRAPH_SIZE) {
        q->nodes[q->rear++] = node;
        fprintf(file, "R,%u\n",&node);
        fprintf(file, "W,%u,%u\n",&q->nodes[q->rear-1],node);
        fprintf(file, "W,%u,%u\n",&q->rear,q->rear);
    }
}

Node* dequeue(Queue* q) {
    fprintf(file, "R,%u\n",&q->front);
    fprintf(file, "R,%u\n",&q->rear);
    if (q->front < q->rear) {
        fprintf(file, "R,%u\n",&q->nodes[q->front]);
        fprintf(file, "W,%u,%u\n",&q->front,q->front + 1);
        return q->nodes[q->front++];
    }
    return NULL;
}

bool isQueueEmpty(Queue* q) {
    fprintf(file, "R,%u\n",&q->front);
    fprintf(file, "R,%u\n",&q->rear);
    return q->front == q->rear;
}

Node* createNode(int value) {
    Node* node = (Node*)malloc(sizeof(Node));
    node->value = value;
    node->neighbourCount = 0;
    node->visited = false;
    return node;
}

void addEdge(Node* src, Node* dest) {
    src->neighbours[src->neighbourCount++] = dest;
    dest->neighbours[dest->neighbourCount++] = src;
}

void bfs(Node* startNode) {
    Queue q;
    initializeQueue(&q);
    fprintf(file, "W,%u,1\n",&startNode->visited);
    startNode->visited = true;
    enqueue(&q, startNode);

    while (!isQueueEmpty(&q)) {
        Node* current = dequeue(&q);
        int i = 0;
        fprintf(file, "W,%u,0\n",&i);
        fprintf(file, "R,%u\n",&i);
        fprintf(file, "R,%u\n",&current->neighbourCount);
        for (; i < current->neighbourCount; i++) {
            Node* neighbour = current->neighbours[i];

            fprintf(file, "W,%u,%u\n",&neighbour, current->neighbours[i]);
            fprintf(file, "R,%u\n",&neighbour->visited);

            if (!neighbour->visited) {
                neighbour->visited = true;
                fprintf(file, "W,%u,1\n",&neighbour->visited);

                enqueue(&q, neighbour);
            }


            fprintf(file, "W,%u,%u\n",&i,i+1);
            fprintf(file, "R,%u\n",&i);
            fprintf(file, "R,%u\n",&current->neighbourCount);
        }
    }
}

int main() {
    file = fopen("../examples/bfs.csv", "w");
    if (!file) {
        printf("Failed to open file\n");
        return;
    }
    Node* graph[GRAPH_SIZE];
    for (int i = 0; i < GRAPH_SIZE; i++) {
        graph[i] = createNode(i);
    }

    for(int i= 0; i < GRAPH_SIZE - 1; i++) {
        addEdge(graph[i],graph[i+1]);
    }

    bfs(graph[0]);

    for (int i = 0; i < GRAPH_SIZE; i++) {
        free(graph[i]);
    }

    return 0;
}
