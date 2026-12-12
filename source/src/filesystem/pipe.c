#include <stddef.h>

#include <filesystem/pipe.h>
#include <filesystem/directory_entry.h>

#include <scheduler/scheduler.h>

#include <debug/printf.h>

#include <util/heap/heap.h>

static inline bool pipe_push(pipe_t * pipe, char c) {
    if (pipe->size == PIPE_BUFFER_SIZE) return false;

    pipe->buffer[(pipe->start + pipe->size) % PIPE_BUFFER_SIZE] = c;

    pipe->size++;

    event_invoke(pipe->read_ready);

    return true;
}

static inline bool pipe_pop(pipe_t * pipe, char * c) {
    if (pipe->size == 0) return false;

    *c = pipe->buffer[pipe->start];
    pipe->start++;
    pipe->size--;

    event_invoke(pipe->write_ready);

    return true;
}

pipe_t * pipe_init(void) {
    pipe_t * pipe = heap_alloc_debug(sizeof(pipe_t), "pipe");

    pipe->start  = 0;
    pipe->size   = 0;
    pipe->buffer = heap_alloc_debug(PIPE_BUFFER_SIZE, "pipe buffer");

    pipe->read_ready = event_init();
    pipe->write_ready = event_init();

    return pipe;
}

int pipe_free(pipe_t * pipe) {
    event_free(pipe->read_ready);
    event_free(pipe->write_ready);

    heap_free(pipe->buffer);
    heap_free(pipe);

    return 0;
}

void pipe_deref(pipe_t * pipe) {
    event_invoke(pipe->read_ready);
}

int pipe_read(fs_directory_entry_t * dirent, char * data, fs_size_t size, fs_size_t offset, fs_size_t * read) {
    pipe_t * pipe = dirent->pipe;

    if (dirent->references == 1) {
        *read = 0;
        return 0;
    }

    for (fs_size_t i = 0; i < size; i++) {
        while (!pipe_pop(pipe, &data[i])) {
            if (i == 0) {
                scheduler_await(pipe->read_ready);

                if (dirent->references == 1) {
                    *read = 0;
                    return 0;
                }
            }
            else {
                *read = i;
                return 0;
            }
        }
    }

    *read = size;
    return 0;
}

int pipe_write(fs_directory_entry_t * dirent, const char * data, fs_size_t size, fs_size_t offset, fs_size_t * wrote) {
    pipe_t * pipe = dirent->pipe;

    for (fs_size_t i = 0; i < size; i++) {
        while (!pipe_push(pipe, data[i])) {
            scheduler_await(pipe->write_ready);
        }
    }

    *wrote = size;
    return 0;
}
