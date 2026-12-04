#ifndef WINDOWS_HOST_H
#define WINDOWS_HOST_H

#include "../shared/LineRingBuffer.h"
#include "../shared/Segment.h"
#include "../shared/RingBuffer.h"
#include "../shared/Color.h"
#include <godot_cpp/classes/text_edit.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_action.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/syntax_highlighter.hpp>
#include <godot_cpp/classes/font.hpp>
#include <windows.h>

enum class ParseState {
    Normal,
    Escape,
    CSI
};

class AnsiHighlighter : public godot::SyntaxHighlighter {
    GDCLASS(AnsiHighlighter, SyntaxHighlighter);

protected:
    static void _bind_methods();

public:
    godot::Dictionary _get_line_syntax_highlighting(int line) const override;
};

class WindowsHost : public godot::TextEdit {
    GDCLASS(WindowsHost, TextEdit);

    SECURITY_ATTRIBUTES sa{};
    HANDLE child_stdin_read, parent_stdin_write;
    HANDLE parent_stdout_read, child_stdout_write;
    HPCON hPC;
    COORD size{80, 25};
    SIZE_T attrSize = 0;
    STARTUPINFOEXW si;
    PROCESS_INFORMATION pi{};
    bool running = false;

    static constexpr uint8_t TOTAL_MAX_COLS{120};
    static constexpr float_t AMOUNT_TO_DARKEN_NON_BOLD_COLORS{1.15};
    static constexpr uint8_t MAX_HISTORY_SIZE{100};
    static constexpr uint32_t MAX_TERMINAL_SCROLLBACK_LINES{22600};

    godot::String input;
    godot::Vector2i input_start_line_col{0, 0};
    godot::Ref<godot::Font> font;

    Segment current;

    godot::String history_temp;
    int32_t history_index{0};
    RingBuffer<godot::String> history{static_cast<size_t>(MAX_HISTORY_SIZE)};

    godot::Ref<AnsiHighlighter> highlighter;

    LineRingBuffer segments{static_cast<size_t>(MAX_TERMINAL_SCROLLBACK_LINES)};

    static bool fileExists(const char *path);
    void loadHistory(uint32_t max_lines);

    void clampCaret();
    [[nodiscard]] int32_t getRelativeCaretIndex() const;
    [[nodiscard]] bool isAfterReadOnlyText() const;

    static bool isNavigationKey(const godot::Ref<godot::InputEventKey> &event);

    void pushToSegments(godot::String &frame_text, godot::String &cur_text);
    void getHighlighting(const godot::String &ansi_string, godot::String &frame_text);

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    void startTerminal();
    void endTerminal();
    void writeToTerminal(const godot::String &text);
    godot::String readFromTerminal();

    void _ready() override;
    void _exit_tree() override;
    void _gui_input(const godot::Ref<godot::InputEvent> &event) override;
    void _process(double p_delta) override;
    void _draw() override;
    void _paste(int32_t p_caret_index) override;

    [[nodiscard]] LineRingBuffer& getSegments();
};


#endif // WINDOWS_HOST_H