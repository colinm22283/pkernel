#include <stddef.h>

#include <filesystem/node.h>
#include <filesystem/pipe.h>
#include <filesystem/superblock.h>

#include <util/heap/heap.h>

void fs_node_init(fs_node_t * node) {
    node->delete = false;
    node->references = 1;
    node->size = 0;
}

void fs_node_add_reference(fs_node_t * node) {
    node->references++;
}

void fs_node_release(fs_directory_entry_t * dirent) {
    if (dirent->node != NULL) {
        dirent->node->references--;

        if (dirent->node->references == 0) {
            if (dirent->node->delete) {
                dirent->superblock->superblock_ops->delete(dirent);
            }

            dirent->superblock->superblock_ops->free_node(dirent->superblock, dirent->node);
        }
    }
}
