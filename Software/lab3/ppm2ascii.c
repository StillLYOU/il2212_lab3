



#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <math.h>





typedef struct {
  int *buf;
  size_t cap, r, w, count;
} FIFO_int;

typedef struct {
  double *buf;
  size_t cap, r, w, count;
} FIFO_double;

typedef struct {
  char *buf;
  size_t cap, r, w, count;
} FIFO_char;

static FIFO_int fifo_int_create(size_t cap) {
  FIFO_int q;
  q.buf = (int*)malloc(cap * sizeof(int));
  if (!q.buf) { fprintf(stderr, "malloc failed\n"); exit(1); }
  q.cap = cap; q.r = q.w = q.count = 0;
  return q;
}

static FIFO_double fifo_double_create(size_t cap) {
  FIFO_double q;
  q.buf = (double*)malloc(cap * sizeof(double));
  if (!q.buf) { fprintf(stderr, "malloc failed\n"); exit(1); }
  q.cap = cap; q.r = q.w = q.count = 0;
  return q;
}

static FIFO_char fifo_char_create(size_t cap) {
  FIFO_char q;
  q.buf = (char*)malloc(cap * sizeof(char));
  if (!q.buf) { fprintf(stderr, "malloc failed\n"); exit(1); }
  q.cap = cap; q.r = q.w = q.count = 0;
  return q;
}

static void fifo_int_free(FIFO_int *q)   { free(q->buf); q->buf=NULL; }
static void fifo_double_free(FIFO_double *q){ free(q->buf); q->buf=NULL; }
static void fifo_char_free(FIFO_char *q) { free(q->buf); q->buf=NULL; }

static void fifo_int_push(FIFO_int *q, int x) {
  if (q->count == q->cap) { fprintf(stderr, "FIFO_int overflow\n"); exit(1); }
  q->buf[q->w] = x; q->w = (q->w + 1) % q->cap; q->count++;
}

static int fifo_int_pop(FIFO_int *q) {
  if (q->count == 0) { fprintf(stderr, "FIFO_int underflow\n"); exit(1); }
  int x = q->buf[q->r]; q->r = (q->r + 1) % q->cap; q->count--;
  return x;
}

static void fifo_double_push(FIFO_double *q, double x) {
  if (q->count == q->cap) { fprintf(stderr, "FIFO_double overflow\n"); exit(1); }
  q->buf[q->w] = x; q->w = (q->w + 1) % q->cap; q->count++;
}

static double fifo_double_pop(FIFO_double *q) {
  if (q->count == 0) { fprintf(stderr, "FIFO_double underflow\n"); exit(1); }
  double x = q->buf[q->r]; q->r = (q->r + 1) % q->cap; q->count--;
  return x;
}

static void fifo_char_push(FIFO_char *q, char x) {
  if (q->count == q->cap) { fprintf(stderr, "FIFO_char overflow\n"); exit(1); }
  q->buf[q->w] = x; q->w = (q->w + 1) % q->cap; q->count++;
}

static char fifo_char_pop(FIFO_char *q) {
  if (q->count == 0) { fprintf(stderr, "FIFO_char underflow\n"); exit(1); }
  char x = q->buf[q->r]; q->r = (q->r + 1) % q->cap; q->count--;
  return x;
}




static const char asciiLevels[] = " .:-=+/tzUw*0#%@";
static const int nLevels = (int)(sizeof(asciiLevels) - 1); 







static void graySDF(int dimX, int dimY, FIFO_int *ch_in, FIFO_double *ch_out) {
  const int nPixels = dimX * dimY;
  for (int i = 0; i < nPixels; i++) {
    int r = fifo_int_pop(ch_in);
    int g = fifo_int_pop(ch_in);
    int b = fifo_int_pop(ch_in);
    double y = (double)r * 0.3125 + (double)g * 0.5625 + (double)b * 0.125;
    fifo_double_push(ch_out, y);
  }
}


static void asciiSDF(int dimX, int dimY, FIFO_double *ch_in, FIFO_char *ch_out) {
  const int nPixels = dimX * dimY;
  for (int i = 0; i < nPixels; i++) {
    double v = fifo_double_pop(ch_in);
    
    if (v < 0.0) v = 0.0;
    if (v > 255.0) v = 255.0;
    int level = (int)floor((double)(nLevels - 1) * (v / 255.0));
    if (level < 0) level = 0;
    if (level > nLevels - 1) level = nLevels - 1;
    fifo_char_push(ch_out, asciiLevels[level]);
  }
}







static int next_token(FILE *fp, char *tok, size_t tok_sz) {
  int c;

  
  while ((c = fgetc(fp)) != EOF) {
    if (isspace(c)) continue;
    if (c == '#') {
      
      while ((c = fgetc(fp)) != EOF && c != '\n') {}
      continue;
    }
    
    size_t i = 0;
    tok[i++] = (char)c;
    while (i < tok_sz - 1 && (c = fgetc(fp)) != EOF && !isspace(c) && c != '#') {
      tok[i++] = (char)c;
    }
    tok[i] = '\0';

    
    if (c == '#') {
      while ((c = fgetc(fp)) != EOF && c != '\n') {}
    }
    return 1;
  }
  return 0;
}

static int read_ppm_p3(const char *path, int *W, int *H, int *maxval, int **pixels_out) {
  FILE *fp = fopen(path, "r");
  if (!fp) { perror("fopen"); return 0; }

  char tok[128];

  if (!next_token(fp, tok, sizeof(tok)) || strcmp(tok, "P3") != 0) {
    fprintf(stderr, "Not a P3 PPM file\n");
    fclose(fp);
    return 0;
  }

  if (!next_token(fp, tok, sizeof(tok))) { fclose(fp); return 0; }
  *W = atoi(tok);
  if (!next_token(fp, tok, sizeof(tok))) { fclose(fp); return 0; }
  *H = atoi(tok);
  if (!next_token(fp, tok, sizeof(tok))) { fclose(fp); return 0; }
  *maxval = atoi(tok);

  if (*W <= 0 || *H <= 0 || *maxval <= 0) {
    fprintf(stderr, "Invalid PPM header values\n");
    fclose(fp);
    return 0;
  }

  const int n = 3 * (*W) * (*H);
  int *pix = (int*)malloc((size_t)n * sizeof(int));
  if (!pix) { fprintf(stderr, "malloc failed\n"); fclose(fp); return 0; }

  for (int i = 0; i < n; i++) {
    if (!next_token(fp, tok, sizeof(tok))) {
      fprintf(stderr, "PPM data ended early\n");
      free(pix);
      fclose(fp);
      return 0;
    }
    pix[i] = atoi(tok);
  }

  fclose(fp);
  *pixels_out = pix;
  return 1;
}





int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr, "Usage: %s input.ppm\n", argv[0]);
    return 1;
  }

  int W, H, maxval;
  int *pix = NULL;
  if (!read_ppm_p3(argv[1], &W, &H, &maxval, &pix)) return 1;

  
  const int nRGB = 3 * W * H;
  if (maxval != 255) {
    for (int i = 0; i < nRGB; i++) {
      double scaled = (double)pix[i] * 255.0 / (double)maxval;
      if (scaled < 0) scaled = 0;
      if (scaled > 255) scaled = 255;
      pix[i] = (int)lrint(scaled);
    }
  }

  
  FIFO_int    ch_rgb  = fifo_int_create((size_t)nRGB);
  FIFO_double ch_gray = fifo_double_create((size_t)(W * H));
  FIFO_char   ch_txt  = fifo_char_create((size_t)(W * H));

  
  for (int i = 0; i < nRGB; i++) fifo_int_push(&ch_rgb, pix[i]);

  
  graySDF(W, H, &ch_rgb, &ch_gray);
  asciiSDF(W, H, &ch_gray, &ch_txt);

  
  for (int y = 0; y < H; y++) {
    for (int x = 0; x < W; x++) {
      putchar(fifo_char_pop(&ch_txt));
    }
    putchar('\n');
  }

  
  free(pix);
  fifo_int_free(&ch_rgb);
  fifo_double_free(&ch_gray);
  fifo_char_free(&ch_txt);
  return 0;
}
