# Verified H1 Message Box API

Public header: `sdk/include/h1_dialogs.h`.

```c
int h1_message_box(
    h1_u32 parent,
    const char *message,
    const char *title,
    h1_u32 flags
);
```

The function is H1 GUI service-table entry `+0x2B8`. It is synchronous: the
call returns after the modal dialog is dismissed. The caller does not own a
window or allocation and therefore has no separate cleanup operation.

## 确认框用法（H1 / Y100 V1.41）

在前台调用，`parent` 传 0，正文在前，标题在后。中文字符串用 GBK 编码。
确认框会阻塞调用者，直到用户做出选择。直接传下表中的完整参数。

| flags | 数值 | 按钮和初始焦点 |
| --- | --- | --- |
| `H1_MB_OK` | `0x000` | 单个“确定” |
| `H1_MB_YES_NO` | `0x002` | 左“是”、右“否”，默认“是” |
| `H1_MB_YES_NO_DEFAULT_NO` | `0x102` | 左“是”、右“否”，默认“否” |

| 双按钮操作 | 返回常量 | 数值 |
| --- | --- | --- |
| 选“是” | `H1_MB_RESULT_YES` | 6 |
| 选“否” | `H1_MB_RESULT_NO` | 7 |
| 按退出键取消 | `H1_MB_RESULT_CANCEL` | 2 |

三个值都非零。不要用 `if (result)` 判断用户是否同意。退出时建议默认选“否”，
只有明确选择“是”才结束应用。其他返回值都保留当前状态。

```c
#include "h1_dialogs.h"

static int confirm_exit(void)
{
    /* “退出游戏吗？” encoded as GBK, independent of the source charset. */
    static const char question[] = "\xcd\xcb\xb3\xf6\xd3\xce\xcf\xb7\xc2\xf0\xa3\xbf";
    int result = h1_message_box(0, question, "Game", H1_MB_YES_NO_DEFAULT_NO);
    return result == H1_MB_RESULT_YES;
}
```

### 从全屏游戏调用

1. 暂停游戏时钟和音频，等触发弹窗的按键松开，避免长按被下一层界面接收。
2. 如果已用 `h1_game_open()` 占用游戏窗口，先调用 `h1_game_close()`。直接在游戏窗口内调用可能接收到了按键，屏幕上却看不到弹窗。
3. 需要保留暂停画面时，用 `h1_blit_rgb565()` 和 `h1_present_full_screen()` 把画面交给系统，再调用上面的 `confirm_exit()`。
4. 继续游戏时，检查 `h1_game_open()` 和 `h1_game_framebuffer_get()` 的返回值，重新取得帧缓冲并完整重绘。等关闭弹窗的按键松开，再恢复计时和音频。不要沿用关闭前的显存指针。

游戏窗口接口见 [原生游戏开发指南](../native-games.md)。普通 GUI 应用不需要切换游戏窗口。

## Verification

- H1 firmware implementation: `0x800FD204`, named
  `h1_gui_message_box` in `project-h1.elf.i64`.
- Representative H1 firmware callers establish argument order as
  `(parent, body, title, flags)`.
- Independent source: `examples/basic/hello_dialog/hello_dialog.c`.
- Standalone BDA: `build/H1SDKTest.bda`, linked at `0x83C00020` and loaded
  through the ordinary H1 BDA loader.
- ARM64-hosted H1 emulator result on 2026-07-24: title and multiline body both
  rendered, the confirm button dismissed the dialog, and execution returned to
  the same mathematics-category desktop without a panic, hang, or reset.

- A V1.41 firmware emulator probe compared `0x002` and `0x102`. Confirming
  the initial selection returned 6 and 7 respectively. With `0x102`, Left
  followed by Confirm returned 6 and Back returned 2.
- On a physical V1.41 H1, a full-screen application released its game window
  before showing `0x102`. The initial selection was No. Confirm and tapping
  No returned 7. Back returned 2. Left followed by Confirm took the Yes-only
  exit path. Cancelling restored playback and the display.
- Nonzero parents, other layouts and the numeric return value of the
  single-button layout are outside this verification.
