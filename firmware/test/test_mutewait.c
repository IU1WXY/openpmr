/* mute-wait: the TX switch's wait for the audio interrupt's muted blocks (radio_management.c's own
 * RadioManagement_MuteWait, cut out by the Makefile) ends 20 ms after the last block when that interrupt has
 * stopped. Before, both waits (to transmit, to receive) had no limit: the switch to receive never got to the
 * steps that put PB1 and PA9 low. That the switch then refuses the key-up, and unkeys, is the panel
 * simulator's txnoaudio scene. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static struct { volatile uint32_t audio_dac_muting_buffer_count; } ts;

/* time moves by the wait's reads of the clock: 4 a ms here */
static uint32_t base, reads, block_ms, stop_at;   /* a block each block_ms (0: never), until stop_at blocks */
static uint32_t sent, sent_ms;

static uint32_t HAL_GetTick(void)
{
    const uint32_t ms = ++reads / 4u;
    if (reads > 40000u) { printf("FAIL: no end of the wait in 10 s\n"); exit(1); }
    if (block_ms != 0u && sent < stop_at && ms - sent_ms >= block_ms && ts.audio_dac_muting_buffer_count > 0u)
    {
        ts.audio_dac_muting_buffer_count--;
        sent++;
        sent_ms = ms;
    }
    return base + ms;
}

#include WAIT

static bool run(uint32_t count, uint32_t every_ms, uint32_t blocks, uint32_t at, uint32_t *took)
{
    ts.audio_dac_muting_buffer_count = count;
    block_ms = every_ms; stop_at = blocks; base = at;
    reads = sent = sent_ms = 0;
    const bool r = RadioManagement_MuteWait();
    *took = reads / 4u;
    return r;
}

int main(void)
{
    uint32_t ms;
    CHECK(run(0, 1, 999, 0, &ms) && ms == 0, "nothing muted: no wait, %u ms", (unsigned)ms);
    CHECK(run(2, 1, 999, 0, &ms) && ms <= 3, "the switch's two blocks: %u ms", (unsigned)ms);
    CHECK(run(195, 1, 999, 0, &ms) && ms >= 195 && ms <= 200, "a band change's 195 blocks are waited for in full: %u ms", (unsigned)ms);
    CHECK(run(3, 19, 999, 0, &ms) && ms >= 57 && ms <= 60, "slow blocks, each inside the limit: %u ms", (unsigned)ms);
    CHECK(!run(2, 0, 0, 0, &ms) && ms >= 20 && ms <= 23, "the clock stopped: ended after %u ms", (unsigned)ms);
    CHECK(!run(195, 1, 100, 0, &ms) && ms >= 120 && ms <= 123, "stopped on the way, 20 ms after the last block: %u ms", (unsigned)ms);
    CHECK(ts.audio_dac_muting_buffer_count == 95, "the count is left to the interrupt: %u", (unsigned)ts.audio_dac_muting_buffer_count);
    CHECK(!run(2, 0, 0, 0xFFFFFFF5u, &ms) && ms >= 20 && ms <= 23, "over the tick's wrap: %u ms", (unsigned)ms);
    CHECK(run(195, 1, 999, 0xFFFFFFF5u, &ms) && ms <= 200, "blocks over the wrap: %u ms", (unsigned)ms);
    printf("mutewait: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
