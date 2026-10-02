// Buffer cache.
//
// The buffer cache is a linked list of buf structures holding
// cached copies of disk block contents.  Caching disk blocks
// in memory reduces the number of disk reads and also provides
// a synchronization point for disk blocks used by multiple processes.
//
// Interface:
// * To get a buffer for a particular disk block, call bread.
// * After changing buffer data, call bwrite to write it to disk.
// * When done with the buffer, call brelse.
// * Do not use the buffer after calling brelse.
// * Only one process at a time can use a buffer,
//     so do not keep them longer than necessary.


#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "riscv.h"
#include "defs.h"
#include "fs.h"
#include "buf.h"

#define NBUCKET 13
#define HASH(blockno) ((blockno) % NBUCKET)

extern uint ticks;

struct hashbuf {
  struct spinlock lock;
  struct buf head;     // 每個bucket的head
};

struct {
  struct spinlock lock; // eviction時仍然要取得的global lock
  struct buf buf[NBUF];

  // Linked list of all buffers, through prev/next.
  // Sorted by how recently the buffer was used.
  // head.next is most recent, head.prev is least.
  // struct buf head;
  struct hashbuf buckets[NBUCKET];
} bcache;

void
binit(void)
{
  struct buf *b;

  initlock(&bcache.lock, "bcache");

  // Create linked list of buffers
  for(int i = 0; i < NBUCKET; i++) {
    bcache.buckets[i].head.prev = 0;
    bcache.buckets[i].head.next = 0;
    initlock(&bcache.buckets[i].lock, "bcache.bucket");
  }
  // 全部先掛到bucket 0內，用one direction list就好
  for(b = bcache.buf; b < bcache.buf + NBUF; b++) {
    initsleeplock(&b->lock, "buffer");
    b->next = bcache.buckets[0].head.next;
    bcache.buckets[0].head.next = b;
  }
  /*
  bcache.head.prev = &bcache.head;
  bcache.head.next = &bcache.head;
  for(b = bcache.buf; b < bcache.buf+NBUF; b++){
    b->next = bcache.head.next;
    b->prev = &bcache.head;
    initsleeplock(&b->lock, "buffer");
    bcache.head.next->prev = b;
    bcache.head.next = b;
  }
  */
}

// Look through buffer cache for block on device dev.
// If not found, allocate a buffer.
// In either case, return locked buffer.
static struct buf*
bget(uint dev, uint blockno)
{
  struct buf *b;
  int bid = HASH(blockno);

  acquire(&bcache.buckets[bid].lock);

  // Is the block already cached?
  for(b = bcache.buckets[bid].head.next; b != 0; b = b->next){
    if(b->dev == dev && b->blockno == blockno){
      b->refcnt++;
      release(&bcache.buckets[bid].lock);
      acquiresleep(&b->lock);
      return b;
    }
  }
  release(&bcache.buckets[bid].lock);

  // Not cached.
  // Recycle the least recently used (LRU) unused buffer.
  // 沒有cache: 從所有buffer中找到LRU (refcnt==0 && timestamp最小)
  // 為了遵守Global Lock Order
  acquire(&bcache.lock); // 要global搜尋需要取得global lock
  acquire(&bcache.buckets[bid].lock);
  /*
  for(b = bcache.head.prev; b != &bcache.head; b = b->prev){
    if(b->refcnt == 0) {
      b->dev = dev;
      b->blockno = blockno;
      b->valid = 0;
      b->refcnt = 1;
      release(&bcache.lock);
      acquiresleep(&b->lock);
      return b;
    }
  }
  */
  // 在短暫的release block時，可能已經有人載入了，所以要再檢查一次
  for(b = bcache.buckets[bid].head.next; b != 0; b = b->next){
    if(b->dev == dev && b->blockno == blockno){
      b->refcnt++;
      release(&bcache.buckets[bid].lock);
      release(&bcache.lock);
      acquiresleep(&b->lock);
      return b;
    }
  }
  release(&bcache.buckets[bid].lock);
  
  // 從別的bucket (victim) 找LRU
  struct buf *victim = 0;
  uint oldest_time = 0xffffffff;
  int vid = -1;
  for(int i = 0; i < NBUCKET; i++) {
    acquire(&bcache.buckets[i].lock);
    for(b = bcache.buckets[i].head.next; b != 0; b = b->next) {
      if(b->refcnt == 0 && b->timestamp < oldest_time){
        oldest_time = b->timestamp;
        victim = b;
        vid = i;
      }
    }
    release(&bcache.buckets[i].lock);
  }
  // 此時只剩下victim候選人的bucket還上lock
  if(!victim) {
    release(&bcache.buckets[vid].lock);
    release(&bcache.lock);
    panic("bget: no buffers");
  }


  if(vid < bid) {
    acquire(&bcache.buckets[vid].lock);
    acquire(&bcache.buckets[bid].lock);
  } else if (vid == bid) {
    acquire(&bcache.buckets[bid].lock);
  } else {
    acquire(&bcache.buckets[bid].lock);
    acquire(&bcache.buckets[vid].lock);
  }

  // 從舊 bucket 鏈表中拔出 victim
  struct hashbuf *src_bucket = &bcache.buckets[vid];
  struct buf *prev = &src_bucket->head;
  for(b = src_bucket->head.next; b != 0; b = b->next){
    if(b == victim){
      prev->next = b->next;
      break;
    }
    prev = b;
  }

  // 插入bid = HASH(blockno)
  victim->dev = dev;
  victim->blockno = blockno;
  victim->valid = 0;
  victim->refcnt = 1;

  victim->next = bcache.buckets[bid].head.next;
  bcache.buckets[bid].head.next = victim;
  
  if(vid < bid) {
    release(&bcache.buckets[bid].lock);
    release(&bcache.buckets[vid].lock);
  } else if (vid == bid) {
    release(&bcache.buckets[bid].lock);
  } else {
    release(&bcache.buckets[vid].lock);
    release(&bcache.buckets[bid].lock);
  }
  release(&bcache.lock);
  acquiresleep(&victim->lock);
  return victim;
}

// Return a locked buf with the contents of the indicated block.
struct buf*
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if(!b->valid) {
    virtio_disk_rw(b, 0);
    b->valid = 1;
  }
  return b;
}

// Write b's contents to disk.  Must be locked.
void
bwrite(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("bwrite");
  virtio_disk_rw(b, 1);
}

// Release a locked buffer.
// Move to the head of the most-recently-used list.
void
brelse(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("brelse");

  releasesleep(&b->lock);

  int bid = HASH(b->blockno);
  acquire(&bcache.buckets[bid].lock);
  b->refcnt--;
  if (b->refcnt == 0) {
    // no one is waiting for it.
    /*
    b->next->prev = b->prev;
    b->prev->next = b->next;
    b->next = bcache.buckets[bid].head.next;
    b->prev = &bcache.buckets[bid].head;
    bcache.buckets[bid].head.next->prev = b;
    bcache.buckets[bid].head.next = b;
    */
    // 利用timestamp紀錄LRU，這樣就不用把node移動到head後方
    b->timestamp = ticks;
  }
  
  release(&bcache.buckets[bid].lock);
}

void
bpin(struct buf *b) {
  int bid = HASH(b->blockno);
  acquire(&bcache.buckets[bid].lock);
  b->refcnt++;
  release(&bcache.buckets[bid].lock);
}

void
bunpin(struct buf *b) {
  int bid = HASH(b->blockno);
  acquire(&bcache.buckets[bid].lock);
  b->refcnt--;
  release(&bcache.buckets[bid].lock);
}


