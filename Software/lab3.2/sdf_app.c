#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

typedef int token;




typedef struct {
    token *buf;
    size_t size;
    size_t r, w;
    size_t count;
} channel;

channel createFIFO(token* buffer, size_t size) {
    channel ch;
    ch.buf = buffer;
    ch.size = size;
    ch.r = ch.w = ch.count = 0;
    return ch;
}

void readToken(channel ch, token* data) {
    
    
    
    
    
    (void)ch; (void)data;
    fprintf(stderr, "readToken(channel ch, ...) called by value - "
                    "use readTokenRef(channel* ch, ...) instead.\n");
    exit(1);
}

void writeToken(channel ch, token data) {
    (void)ch; (void)data;
    fprintf(stderr, "writeToken(channel ch, ...) called by value - "
                    "use writeTokenRef(channel* ch, ...) instead.\n");
    exit(1);
}


static void readTokenRef(channel* ch, token* data) {
    if (ch->count == 0) {
        fprintf(stderr, "FIFO underflow\n");
        exit(1);
    }
    *data = ch->buf[ch->r];
    ch->r = (ch->r + 1) % ch->size;
    ch->count--;
}

static void writeTokenRef(channel* ch, token data) {
    if (ch->count == ch->size) {
        fprintf(stderr, "FIFO overflow\n");
        exit(1);
    }
    ch->buf[ch->w] = data;
    ch->w = (ch->w + 1) % ch->size;
    ch->count++;
}




void actor11SDF(int consum, int prod,
                channel* ch_in, channel* ch_out,
                void (*f)(token*, token*)) {
    token input[consum], output[prod];
    for (int i = 0; i < consum; i++) readTokenRef(ch_in, &input[i]);
    f(input, output);
    for (int i = 0; i < prod; i++) writeTokenRef(ch_out, output[i]);
}

void actor12SDF(int consum, int prod1, int prod2,
                channel* ch_in, channel* ch_out1, channel* ch_out2,
                void (*f)(token*, token*, token*)) {
    token input[consum], output1[prod1], output2[prod2];
    for (int i = 0; i < consum; i++) readTokenRef(ch_in, &input[i]);
    f(input, output1, output2);
    for (int i = 0; i < prod1; i++) writeTokenRef(ch_out1, output1[i]);
    for (int i = 0; i < prod2; i++) writeTokenRef(ch_out2, output2[i]);
}

void actor21SDF(int consum1, int consum2, int prod,
                channel* ch_in1, channel* ch_in2, channel* ch_out,
                void (*f)(token*, token*, token*)) {
    token input1[consum1], input2[consum2], output[prod];
    for (int i = 0; i < consum1; i++) readTokenRef(ch_in1, &input1[i]);
    for (int i = 0; i < consum2; i++) readTokenRef(ch_in2, &input2[i]);
    f(input1, input2, output);
    for (int i = 0; i < prod; i++) writeTokenRef(ch_out, output[i]);
}




void actor22SDF(int consum1, int consum2, int prod1, int prod2,
                channel* ch_in1, channel* ch_in2,
                channel* ch_out1, channel* ch_out2,
                void (*f)(token*, token*, token*, token*)) {
    token input1[consum1], input2[consum2], output1[prod1], output2[prod2];

    for (int i = 0; i < consum1; i++) readTokenRef(ch_in1, &input1[i]);
    for (int i = 0; i < consum2; i++) readTokenRef(ch_in2, &input2[i]);

    f(input1, input2, output1, output2);

    for (int i = 0; i < prod1; i++) writeTokenRef(ch_out1, output1[i]);
    for (int i = 0; i < prod2; i++) writeTokenRef(ch_out2, output2[i]);
}





void f_1(token* in, token* out) {
    out[0] = in[0] + in[1];
}


void f_2(token* in, token* out) {
    out[0] = in[0];
    out[1] = in[0] + 1;
}


void f_3(token* in1, token* in2, token* out) {
    out[0] = in1[0] + in1[1] + in2[0];
}


void f_4(token* in1, token* in2, token* out1, token* out2) {
    token sum = in1[0] + in1[1];
    token z   = in2[0];
    out1[0] = sum + z;      
    out2[0] = sum;          
    out2[1] = sum + z;      
}




int main(void) {
    
    const size_t SZ_IN1 = 32, SZ_IN2 = 32, SZ_S1 = 32, SZ_S2 = 32, SZ_S3 = 32, SZ_S4 = 32, SZ_OUT = 32;

    token *buf_in1 = malloc(SZ_IN1 * sizeof(token));
    token *buf_in2 = malloc(SZ_IN2 * sizeof(token));
    token *buf_s1  = malloc(SZ_S1  * sizeof(token));
    token *buf_s2  = malloc(SZ_S2  * sizeof(token));
    token *buf_s3  = malloc(SZ_S3  * sizeof(token));
    token *buf_s4  = malloc(SZ_S4  * sizeof(token));
    token *buf_out = malloc(SZ_OUT * sizeof(token));
    if (!buf_in1 || !buf_in2 || !buf_s1 || !buf_s2 || !buf_s3 || !buf_s4 || !buf_out) {
        fprintf(stderr, "malloc failed\n");
        return 1;
    }

    channel ch_in1 = createFIFO(buf_in1, SZ_IN1);
    channel ch_in2 = createFIFO(buf_in2, SZ_IN2);
    channel ch_s1  = createFIFO(buf_s1,  SZ_S1);
    channel ch_s2  = createFIFO(buf_s2,  SZ_S2);
    channel ch_s3  = createFIFO(buf_s3,  SZ_S3);
    channel ch_s4  = createFIFO(buf_s4,  SZ_S4);   
    channel ch_out = createFIFO(buf_out, SZ_OUT);

    
    writeTokenRef(&ch_s4, 0);

    printf("SDF running. Per iteration enter 4 integers for input1 and 1 integer for input2.\n");
    printf("Example: in1: a b c d, in2: e\n");
    printf("Ctrl+C to stop.\n\n");

    while (1) {
        
        token t;
        printf("Enter 4 tokens for s_in1: ");
        fflush(stdout);
        for (int i = 0; i < 4; i++) {
            if (scanf("%d", &t) != 1) return 0;
            writeTokenRef(&ch_in1, t);
        }
        printf("Enter 1 token for s_in2: ");
        fflush(stdout);
        if (scanf("%d", &t) != 1) return 0;
        writeTokenRef(&ch_in2, t);

        
        
        actor11SDF(2, 1, &ch_in1, &ch_s1, f_1);
        actor11SDF(2, 1, &ch_in1, &ch_s1, f_1);

        
        actor21SDF(2, 1, 1, &ch_s1, &ch_s4, &ch_s3, f_3);

        
        actor11SDF(1, 2, &ch_in2, &ch_s2, f_2);

        
        actor22SDF(2, 1, 1, 2, &ch_s2, &ch_s3, &ch_s4, &ch_out, f_4);

        
        token o0, o1;
        readTokenRef(&ch_out, &o0);
        readTokenRef(&ch_out, &o1);
        printf("Output tokens: %d %d\n\n", o0, o1);
    }

    
    return 0;
}
