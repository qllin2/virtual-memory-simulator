#include "memory.h"

int main(int argc, char *argv[]) {

    char *filename = NULL;
    char *task = NULL;

    // Parse command line arguments
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
            filename = argv[++i];
        } else if (strcmp(argv[i], "-t") == 0 && i + 1 < argc) {
            task = argv[++i];
        }
    }

    // Check if required arguments are provided
    if (filename == NULL || task == NULL) {
        fprintf(stderr, "Usage: translate -f <filename> -t <task>\n");
        return 1;
    }

    // Get the task handler
    TaskHandler task_handler = get_task_handler(task);
    if (task_handler == NULL) {
        fprintf(stderr, "Error: Unsupported task '%s'\n", task);
        return 1;
    }

    // Open input file
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        fprintf(stderr, "Error: Cannot open file %s\n", filename);
        return 1;
    }

    // Initialize the memory context
    MemoryContext context = {
        .page_table = {{0}},
        .next_free_frame = 0,
        .frame_to_page = {0},
        .fifo_head = 0,
        .tlb = NULL
    };

    // Initialize the TLB
    context.tlb = (TLB *)malloc(sizeof(TLB));
    if (context.tlb == NULL) {
        fprintf(stderr, "Error: Failed to allocate memory for TLB\n");
        fclose(file);
        return 1;
    }
    context.tlb->head = NULL;
    context.tlb->tail = NULL;
    context.tlb->count = 0;
    memset(context.tlb->page_map, 0, sizeof(TLBNode*) * NUM_PAGES);

    // Process each line in the file
    char line[32];
    while (fgets(line, sizeof(line), file)) {
        // Create and fill the address info
        AddressInfo info;
        info.logical_address = strtoul(line, NULL, 10);
        parse_address_info(&info);
        task_handler(&info, &context);
    }

    // Free all TLB memory before exiting
    free_tlb_nodes(context.tlb);

    fclose(file);
    return 0;
}

// Get the task handler based on the task name
TaskHandler get_task_handler(const char *task) {
    if (strcmp(task, "task1") == 0) {
        return process_task1;
    } else if (strcmp(task, "task2") == 0) {
        return process_task2;
    } else if (strcmp(task, "task3") == 0) {
        return process_task3;
    } else if (strcmp(task, "task4") == 0) {
        return process_task4;
    }
    return NULL;
}

// Parse the address info
void parse_address_info(AddressInfo *info) {
    unsigned int masked_logical_address = info->logical_address & ADDRESS_MASK;
    info->page_number = (masked_logical_address & PAGE_NUMBER_MASK) >> 12;
    info->offset = masked_logical_address & OFFSET_MASK;
}

// Print the address info
void print_address_info(AddressInfo *info) {
    printf("logical-address=%u,page-number=%u,offset=%u\n", 
    info->logical_address, info->page_number, info->offset);
}

// Process the task 1
void process_task1(AddressInfo *info, MemoryContext *context) {
    print_address_info(info);
}

FrameAllocation allocate_frame(AddressInfo *info, MemoryContext *context) {
    FrameAllocation allocation;
    unsigned int page_number = info->page_number;
    PageTableEntry *page_table = context->page_table;

    // Check if the page is already in memory
    if (page_table[page_number].present == 0) {
        // page fault! allocate a new frame
        if (context->next_free_frame < NUM_FRAMES) {
            // if there is a free frame, allocate it
            uint8_t frame = context->next_free_frame;
            context->next_free_frame++;

            // update the page table
            page_table[page_number].present = 1;
            page_table[page_number].frame_number = frame;
            context->frame_to_page[frame] = page_number;

            // set the page fault and frame number
            allocation.page_fault = 1;
            allocation.frame_number = frame;
            allocation.is_evicted = 0;
        } else {
            // no free frames, find a victim
            uint8_t victim_frame = context->fifo_head;
            unsigned int victim_page = context->frame_to_page[victim_frame];

            // remove the victim page from the page table
            page_table[victim_page].present = 0;

            // add the new page to the page table
            page_table[page_number].present = 1;
            page_table[page_number].frame_number = victim_frame;
            context->frame_to_page[victim_frame] = page_number;
            
            // update the fifo head
            context->fifo_head = (context->fifo_head + 1) % NUM_FRAMES;

            // set the page fault and frame number
            allocation.page_fault = 1;
            allocation.frame_number = victim_frame;
            allocation.evicted_page = victim_page;
            allocation.is_evicted = 1;
        }
    } else {
        // page is already in memory
        allocation.page_fault = 0;
        allocation.frame_number = page_table[page_number].frame_number;
        allocation.is_evicted = 0;
    }

    return allocation;
}

unsigned int translate_address(AddressInfo *info, FrameAllocation *allocation) {
    // get the frame number and offset
    uint8_t frame = allocation->frame_number;
    unsigned int offset = info->offset;

    // calculate the physical address
    unsigned int physical_address = (frame * FRAME_SIZE) + offset;
    return physical_address;
}

void print_task2_result(AddressInfo *info, FrameAllocation *allocation, unsigned int physical_address) {
    printf("page-number=%u,page-fault=%d,frame-number=%u,physical-address=%u\n", 
    info->page_number, allocation->page_fault, allocation->frame_number, physical_address);
}

void process_task2(AddressInfo *info, MemoryContext *context) {
    FrameAllocation allocation = allocate_frame(info, context);
    unsigned int physical_address = translate_address(info, &allocation);
    print_address_info(info);
    print_task2_result(info, &allocation, physical_address);
}

void print_task3_result(FrameAllocation *allocation) {
    if (allocation->is_evicted == 1) {
        printf("evicted-page=%u,freed-frame=%u\n", allocation->evicted_page, allocation->frame_number);
    }
}

void process_task3(AddressInfo *info, MemoryContext *context) {
    FrameAllocation allocation = allocate_frame(info, context);
    unsigned int physical_address = translate_address(info, &allocation);
    print_address_info(info);
    print_task3_result(&allocation);
    print_task2_result(info, &allocation, physical_address);
}

// TLB functions
// move a node to the front of the list (most recently used)
void move_to_head(TLBNode *node, TLB *tlb) {
    // if node is not valid or already at the front, do nothing
    if (!node || node == tlb->head) return;

    // remove node from current position
    if (node->prev) {
        node->prev->next = node->next;
    }

    if (node->next) {
        node->next->prev = node->prev;
    } else {
        tlb->tail = node->prev;
    }

    // add node to the front of the list
    node->next = tlb->head;
    node->prev = NULL;

    if (tlb->head) {
        tlb->head->prev = node;
    }

    tlb->head = node;
}

// add a new TLB entry to the list head
void add_to_head(TLBNode *node, TLB *tlb) {
    if (!node) return;

    node->next = tlb->head;
    node->prev = NULL;

    if (tlb->head) {
        tlb->head->prev = node;
    } else {
        // empty list
        tlb->tail = node;
    }

    tlb->head = node;
    tlb->count++;

    // update the page map
    tlb->page_map[node->page_number] = node;
}

// remove a TLB entry from the list
void remove_node(TLBNode *node, TLB *tlb) {
    if (!node) return;

    // remove node from the page map
    tlb->page_map[node->page_number] = NULL;

    // remove node from the list
    if (node->prev) {
        node->prev->next = node->next;
    } else {
        tlb->head = node->next;
    }

    if (node->next) {
        node->next->prev = node->prev;
    } else {
        tlb->tail = node->prev;
    }

    tlb->count--;
    free(node);
}

// check if the TLB is hit
TLBResult check_tlb(AddressInfo *info, MemoryContext *context) {
    TLBResult tlb_result = {0, 0}; // default not hit

    TLBNode *node = context->tlb->page_map[info->page_number];
    if (node) {
        // TLB hit
        move_to_head(node, context->tlb);
        tlb_result.hit = 1;
        tlb_result.frame_number = node->frame_number;
    }

    return tlb_result;
}

// update the TLB, using LRU replacement policy
void update_tlb(AddressInfo *info, MemoryContext *context, FrameAllocation *allocation, TLBOperation *operation) {
    // create a new TLB entry
    TLBNode *new_node = (TLBNode *)malloc(sizeof(TLBNode));
    if (!new_node) {
        fprintf(stderr, "Error: Failed to allocate memory for TLB node\n");
        return;
    }

    // initialize the new node properly
    new_node->page_number = info->page_number;
    new_node->frame_number = allocation->frame_number;
    new_node->next = NULL;
    new_node->prev = NULL;

    // 设置默认的操作状态
    operation->is_tlb_removed = 0;
    operation->added_page = info->page_number;

    // if the TLB is full, remove the least recently used entry
    if (context->tlb->count == TLB_SIZE) {
        operation->is_tlb_removed = 1;
        operation->removed_page = context->tlb->tail->page_number;
        remove_node(context->tlb->tail, context->tlb);
    }

    // add the new node to the list head
    add_to_head(new_node, context->tlb);
}

// flush the TLB if the evicted page is in TLB
// returns 1 if actually flushed, 0 if not
int flush_tlb_entry(FrameAllocation *allocation, MemoryContext *context) {
    TLBNode *node = context->tlb->page_map[allocation->evicted_page];
    if (node) {
        remove_node(node, context->tlb);
        return 1; // TLB entry was actually flushed
    }
    return 0; // No TLB entry was flushed
}

void process_task4(AddressInfo *info, MemoryContext *context) {
    print_address_info(info);

    // check if the TLB is hit
    TLBResult tlb_result = check_tlb(info, context);

    if (tlb_result.hit) {
        // TLB hit
        FrameAllocation allocation = {
            .frame_number = tlb_result.frame_number,
            .page_fault = 0,
            .is_evicted = 0
        };
        unsigned int physical_address = translate_address(info, &allocation);
        printf("tlb-hit=%d,page-number=%u,frame=%u,physical-address=%u\n", 
        tlb_result.hit, info->page_number, tlb_result.frame_number, physical_address);
    } else {
        // TLB miss
        printf("tlb-hit=%d,page-number=%u,frame=none,physical-address=none\n", 
        tlb_result.hit, info->page_number);
        FrameAllocation allocation = allocate_frame(info, context);

        // if page evicted, flush the TLB entry if necessary
        if (allocation.is_evicted) {
            int was_flushed = flush_tlb_entry(&allocation, context);
            print_task3_result(&allocation);
            if (was_flushed) {
                printf("tlb-flush=%u,tlb-size=%d\n", allocation.evicted_page, context->tlb->count);
            }
        }

        TLBOperation operation = {0};
        // update the TLB
        update_tlb(info, context, &allocation, &operation);

        // print the TLB operation
        if (operation.is_tlb_removed) {
            printf("tlb-remove=%u,tlb-add=%u\n", operation.removed_page, operation.added_page);
        } else {
            printf("tlb-remove=none,tlb-add=%u\n", operation.added_page);
        }

        unsigned int physical_address = translate_address(info, &allocation);
        print_task2_result(info, &allocation, physical_address);
    }
}

// Free all memory allocated for the TLB nodes
void free_tlb_nodes(TLB *tlb) {
    if (tlb == NULL) {
        return;
    }

    TLBNode *current = tlb->head;
    TLBNode *next;
    
    // Free all nodes in the linked list
    while (current != NULL) {
        next = current->next;
        free(current);
        current = next;
    }
    
    // Free the TLB structure itself
    free(tlb);
}