#ifndef APP_APP_H
#define APP_APP_H

/* Entry points called from CubeMX's main.c (inside USER CODE sections). */

#ifdef __cplusplus
extern "C" {
#endif

/** Once, after all MX_*_Init() calls: starts knobs, codec, and audio DMA. */
void App_Init(void);

/** Repeatedly from main()'s while(1): processes an audio block when one is ready. */
void App_Loop(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_APP_H */
