#ifndef H1_DIALOGS_H
#define H1_DIALOGS_H

#include "h1_runtime.h"

#define H1_GUI_MESSAGE_BOX_OFFSET 0x2B8u

/* H1/Y100 V1.41. Pass one complete button layout as flags.
 * “是”在左，“否”在右。退出、删除等操作建议默认选“否”。 */
#define H1_MB_OK                 0x000u
#define H1_MB_YES_NO             0x002u  /* 默认选“是” */
#define H1_MB_YES_NO_DEFAULT_NO  0x102u  /* 默认选“否” */

/* Results for the Yes/No layouts. All three values are nonzero. */
#define H1_MB_RESULT_CANCEL  2  /* 退出键 */
#define H1_MB_RESULT_YES     6  /* 是 */
#define H1_MB_RESULT_NO      7  /* 否 */

typedef int (*h1_message_box_fn)(
    h1_u32 parent,
    const char *message,
    const char *title,
    h1_u32 flags
);

/* Synchronous foreground dialog. Pass 0 for parent and GBK strings for
 * message and title. Release the direct game window before showing it.
 * 先传正文，再传标题。只有返回 H1_MB_RESULT_YES 才执行确认操作。
 * Example: h1_message_box(0, "Exit?", "Game", H1_MB_YES_NO_DEFAULT_NO)
 *          == H1_MB_RESULT_YES
 * See docs/verified/message_box_api.md for the game window lifecycle. */
static inline int h1_message_box(
    h1_u32 parent,
    const char *message,
    const char *title,
    h1_u32 flags
)
{
    h1_message_box_fn function = (h1_message_box_fn)h1_runtime_entry(
        h1_runtime_table(H1_RUNTIME_GUI_TABLE_SLOT),
        H1_GUI_MESSAGE_BOX_OFFSET
    );
    return function(parent, message, title, flags);
}

#endif
