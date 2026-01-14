#ifndef MEMORY_H
#define MEMORY_H

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
// Address constants
#define LOGICAL_ADDRESS_SIZE 0x400000 // 4MB (2^22 bytes)
#define PAGE_SIZE 0x1000 // 4KB (2^12 bytes)
#define NUM_PAGES 0x400 // 1024 pages (2^10 pages)
#define PHYSICAL_ADDRESS_SIZE 0x100000 // 1MB (2^20 bytes)
#define FRAME_SIZE 0x1000 // 4KB (2^12 bytes)
#define NUM_FRAMES 0x100 // 256 frames (2^8 frames)
#define TLB_SIZE 32 // 32 TLB entries

// Address masks
#define ADDRESS_MASK 0x3FFFFF
#define PAGE_NUMBER_MASK 0x3FF000
#define OFFSET_MASK 0xFFF

// Address info structure
typedef struct {
    unsigned int logical_address;
    unsigned int page_number;
    unsigned int offset;
} AddressInfo;

// page table structure
typedef struct {
    uint8_t present;
    uint8_t frame_number;
} PageTableEntry;

// TLB entry structure(node in the linked list)
typedef struct TLBNode {
    unsigned int page_number;
    uint8_t frame_number;
    struct TLBNode *next;
    struct TLBNode *prev;
} TLBNode;

// TLB structure (direct-address table with linked list)
typedef struct {
    TLBNode *head; // most recently used
    TLBNode *tail; // least recently used
    int count; // current number of entries
    TLBNode *page_map[NUM_PAGES]; // map page number to TLB node
} TLB;

// Memory context structure
typedef struct {
    PageTableEntry page_table[NUM_PAGES];
    uint16_t next_free_frame;
    unsigned int frame_to_page[NUM_FRAMES];
    uint8_t fifo_head; // reach the 256th frame will back to 0
    TLB *tlb;          // TLB structure pointer
} MemoryContext;

// frame allocation structure
typedef struct {
    uint8_t frame_number;
    uint8_t page_fault;
    unsigned int evicted_page;
    uint8_t is_evicted;
} FrameAllocation;

// TLB result structure
typedef struct {
    uint8_t hit;
    uint8_t frame_number;
} TLBResult;

// TLB operation structure
typedef struct {
    uint8_t is_tlb_removed;
    unsigned int removed_page;
    unsigned int added_page;
} TLBOperation;

// Function type for task handlers
typedef void (*TaskHandler)(AddressInfo *info, MemoryContext *context);

// declare functions
void parse_address_info(AddressInfo *info);
void print_address_info(AddressInfo *info);
void process_task1(AddressInfo *info, MemoryContext *context);
TaskHandler get_task_handler(const char *task);
FrameAllocation allocate_frame(AddressInfo *info, MemoryContext *context);
unsigned int translate_address(AddressInfo *info, FrameAllocation *allocation);
void print_task2_result(AddressInfo *info, FrameAllocation *allocation, unsigned int physical_address);
void process_task2(AddressInfo *info, MemoryContext *context);
void print_task3_result(FrameAllocation *allocation);
void process_task3(AddressInfo *info, MemoryContext *context);
void move_to_head(TLBNode *node, TLB *tlb);
void add_to_head(TLBNode *node, TLB *tlb);
void remove_node(TLBNode *node, TLB *tlb);
TLBResult check_tlb(AddressInfo *info, MemoryContext *context);
void update_tlb(AddressInfo *info, MemoryContext *context, FrameAllocation *allocation, TLBOperation *operation);
int flush_tlb_entry(FrameAllocation *allocation, MemoryContext *context);
void process_task4(AddressInfo *info, MemoryContext *context);
void free_tlb_nodes(TLB *tlb);

#endif
