// readbuf.c -- the ring that holds what was read of the film's file (from Sony's sample code)

#include "defs.h"

/*
================
readBufCreate

Empties the ring
================
*/
void readBufCreate(ReadBuf *b)
{
    b->put = b->count = 0;
    b->size = sizeof(b->data);
}

/*
================
readBufDelete

Does nothing
================
*/
void readBufDelete(ReadBuf *b)
{
}

/*
================
readBufBeginPut

How many bytes there is room for, and where
================
*/
int readBufBeginPut(ReadBuf *b, u_char **ptr)
{
    int size = b->size - b->count;

    if (size) {
        *ptr = &b->data[b->put];
    }
    return size;
}

/*
================
readBufEndPut

Says how much was put there
================
*/
int readBufEndPut(ReadBuf *b, int size)
{
    int size_ok = size < b->size - b->count ? size : b->size - b->count;

    b->put = (b->put + size_ok) % b->size;
    b->count += size_ok;

    return size_ok;
}

/*
================
readBufBeginGet

How many bytes are there, and where they begin
================
*/
int readBufBeginGet(ReadBuf *b, u_char **ptr)
{
    if (b->count) {
        *ptr = &b->data[(b->put - b->count + b->size) % b->size];
    }
    return b->count;
}

/*
================
readBufEndGet

Says how much of that was used
================
*/
int readBufEndGet(ReadBuf *b, int size)
{
    int size_ok = size < b->count ? size : b->count;

    b->count -= size_ok;

    return size_ok;
}
