#ifdef WIN32

#include "main.h"
#include "../shared/Color.h"
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/global_constants.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/input_event_action.hpp>
#include <godot_cpp/classes/popup_menu.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <winbase.h>
#include <cstdlib>
#include <string>

void AnsiHighlighter::_bind_methods() {}

godot::Dictionary AnsiHighlighter::_get_line_syntax_highlighting(const int line) const{
    godot::Dictionary res;

    const auto host = cast_to<WindowsHost>(get_text_edit());
    if (!host) return res;

    const auto segments_per_line = host->getSegments();

    if (line < 0) return res;
    for (const auto &seg : segments_per_line[line]) {
        godot::Dictionary style;
        style["color"] = godot::Color::hex(seg.color << 8 | 0xFF);

        res[static_cast<godot::Variant>(seg.starting_column)] = style;
    }

    return res;
}

bool WindowsHost::fileExists(const char *path) {
    if (!path) return false;
    DWORD attr = GetFileAttributesA(path);
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
}

bool WindowsHost::NocaseCMP(const godot::PackedStringArray &shells, const godot::String &target) {
    for (const godot::String& shell : shells) {
        if (shell.nocasecmp_to(target) == 0) return true;
    }
    return false;
}

godot::PackedStringArray WindowsHost::getValidShells() {
    // Supported shells: cmd.exe
    //                   powershell.exe
    godot::PackedStringArray res{};
    const char* cmdPath = getenv("COMSPEC");
    if (cmdPath == nullptr) {
        const std::string fallback32 = std::string{getenv("SystemRoot")} + R"(\System32\cmd.exe)";
        const std::string fallback64 = std::string{getenv("SystemRoot")} + R"(\SysWOW64\cmd.exe)";
        if (!fileExists(fallback32.c_str()))
            godot::UtilityFunctions::printerr("Could not find command prompt in path SystemRoot/System32/cmd.exe");
        else res.push_back(godot::String{fallback32.data()});
        if (!fileExists(fallback64.c_str()))
            godot::UtilityFunctions::printerr("Could not find command prompt in path SystemRoot/SysWOW64/cmd.exe");
        else res.push_back(godot::String{fallback64.data()});
    }
    else res.push_back(godot::String{cmdPath});

    const std::string pwsh32 = std::string{getenv("SystemRoot")} + R"(\System32\WindowsPowerShell\v1.0\powershell.exe)";
    const std::string pwsh64 = std::string{getenv("SystemRoot")} + R"(\SysWOW64\WindowsPowerShell\v1.0\powershell.exe)";
    if (!fileExists(pwsh32.c_str()))
        godot::UtilityFunctions::printerr("Could not find powershell in path SystemRoot/System32/WindowsPowerShell/v1.0/powershell.exe");
    else res.push_back(godot::String{pwsh32.data()});
    if (!fileExists(pwsh64.c_str()))
        godot::UtilityFunctions::printerr("Could not find powershell in path SystemRoot/SysWOW64/WindowsPowerShell/v1.0/powershell.exe");
    else res.push_back(godot::String{pwsh64.data()});
    // Good enough for now
    return res;
}

void WindowsHost::loadHistory(const godot::String& shellName) {
    if (strstr(shellName.utf8().get_data(), "cmd") != nullptr) {
        godot::UtilityFunctions::print("Command prompt does not have a history file therefore history is local only");
        return;
    }
    const char* home_path = std::getenv("APPDATA");
    if (!home_path) {godot::UtilityFunctions::printerr("Appdata env variable not configured/history will be local only"); return;}
    godot::String path = godot::String(home_path) + "/Microsoft/Windows/PowerShell/PSReadLine/ConsoleHost_history.txt";
    if (!fileExists(path.utf8().get_data())) {godot::UtilityFunctions::printerr("Could not locate history file/history will be local only"); return;}

    const godot::Ref<godot::FileAccess> file = godot::FileAccess::open(godot::String(path), godot::FileAccess::READ);

    const auto file_size = file->get_length();

    uint64_t pos{file_size};
    int newline_count{0};
    godot::String fileTextBuffer;

    while (pos > 0 && newline_count <= MAX_HISTORY_SIZE) {
        constexpr uint64_t chunk_size{4096};
        const uint64_t read_size = godot::Math::min(chunk_size, pos);
        pos -= read_size;

        file->seek(pos);
        godot::PackedByteArray bytes = file->get_buffer(static_cast<int64_t>(read_size));
        godot::String chunk = bytes.get_string_from_utf8();

        fileTextBuffer = chunk + fileTextBuffer;
        newline_count += static_cast<int>(chunk.count("\n"));
    }

    file->close();

    fileTextBuffer = fileTextBuffer.replace("\r\n", "\n");

    godot::PackedStringArray lines = fileTextBuffer.split("\n", false);
    if (lines.size() > MAX_HISTORY_SIZE) lines = lines.slice(lines.size() - MAX_HISTORY_SIZE, lines.size());

    godot::UtilityFunctions::print("loaded lines: ", lines.size());

    for (const auto &line : lines) history.push_back(line);
    history_index = static_cast<int>(history.size());
    history_temp = "";
}

void WindowsHost::clampCaret() {
    set_caret_line(input_start_line_col.x);
    set_caret_column(input_start_line_col.y);
}

int32_t WindowsHost::getRelativeCaretIndex() const {
    const int start_line = input_start_line_col.x;
    const int start_col = input_start_line_col.y;

    const int caret_line = get_caret_line();
    const int caret_column = get_caret_column();
    if (!isAfterReadOnlyText()) return -1;

    if (caret_line == start_line) return caret_column - start_col;

    int32_t idx = 0;
    idx += static_cast<int32_t>(get_line(start_line).length());
    for (int i{start_line+1}; i < caret_line; i++) idx += static_cast<int32_t>(get_line(i).length());
    idx += caret_column;

    return idx;
}

bool WindowsHost::isAfterReadOnlyText() const {
    const int input_start_line = input_start_line_col.x;
    const int input_start_col = input_start_line_col.y;

    const int caret_line = get_caret_line();
    const int caret_column = get_caret_column();

    return (caret_line == input_start_line && caret_column >= input_start_col) || caret_line > input_start_line;
}

bool WindowsHost::isNavigationKey(const godot::Ref<godot::InputEventKey> &key_event) {
    const godot::Key key = key_event->get_keycode();
    if (key == godot::KEY_SHIFT || key == godot::KEY_CTRL ||
        key == godot::KEY_ALT || key == godot::KEY_META ||
        key == godot::KEY_CAPSLOCK) return true;

    if (key_event->is_shift_pressed() ||
        key_event->is_ctrl_pressed() ||
        key_event->is_alt_pressed() ||
        key_event->is_meta_pressed()) return true;

    return  key_event->is_action("ui_left") ||
            key_event->is_action("ui_right") ||
            key_event->is_action("ui_home") ||
            key_event->is_action("ui_end") ||
            key_event->is_action("ui_page_up") ||
            key_event->is_action("ui_page_down") ||
            key_event->is_action("ui_focus_next") ||
            key_event->is_action("ui_focus_prev");
}

void WindowsHost::pushToSegments(godot::String &frame_text, godot::String &cur_text) {
    if (cur_text.is_empty()) return;
    frame_text += cur_text;
    current.length = cur_text.length();
    segments.pushSegment(current);
    current.starting_column += static_cast<int32_t>(current.length);
    cur_text = "";
}

void WindowsHost::getHighlighting(const godot::String &ansi_string, godot::String &frame_text){
    godot::String cur_args;
    godot::String cur_text;
    auto parse_state = ParseState::Normal;
    for (int i{0}; i < ansi_string.length(); i++) {
        const auto ch = ansi_string[i];

        if (ch == '\r') continue;

        if (parse_state == ParseState::Normal) {
            if (ch == '\x1b') {
                pushToSegments(frame_text, cur_text);
                parse_state = ParseState::Escape;
                continue;
            }
            if (ch == '\n' || current.starting_column + cur_text.length() >= MAX_COLS_PER_LINE) {
                pushToSegments(frame_text, cur_text);
                frame_text += '\n';
                segments.initNewLine();
                current.starting_column = 0;
                if (ch == '\n') continue;
            }
            cur_text += ch;
        }
        else if (parse_state == ParseState::Escape) {
            if (ch == '[') {parse_state = ParseState::CSI; cur_args = "";}
            else parse_state = ParseState::Normal;
        }
        else {
            if (ch == 'm') {
                AnsiParseHelpers::parseAndApplyColorArgs(current, cur_args, AMOUNT_TO_DARKEN_NON_BOLD_COLORS);
                parse_state = ParseState::Normal;
            }
            else if (ch == 'J') {
                const int code = cur_args.is_empty() ? 0 : static_cast<int>(cur_args.to_int());
                if (code == 2 || code == 3) {
                    frame_text = "";
                    cur_text = "";
                    segments.clear();
                    clear();
                    current.starting_column = 0;
                }
                parse_state = ParseState::Normal;
            }
            else if (ch >= '@' && ch <= '~') parse_state = ParseState::Normal;
            else if (ch != '\n') cur_args += ch;
        }
    }
    pushToSegments(frame_text, cur_text);
}

void WindowsHost::_bind_methods(){
    godot::ClassDB::bind_method(godot::D_METHOD("endTerminal"), &WindowsHost::endTerminal);
    godot::ClassDB::bind_method(godot::D_METHOD("startTerminal"), &WindowsHost::startTerminal);
    godot::ClassDB::bind_method(godot::D_METHOD("writeToTerminal"), &WindowsHost::writeToTerminal);

    godot::ClassDB::bind_method(godot::D_METHOD("get_max_columns_per_line"), &WindowsHost::get_max_columns_per_line);
    godot::ClassDB::bind_method(godot::D_METHOD("get_max_history_size"), &WindowsHost::get_max_history_size);
    godot::ClassDB::bind_method(godot::D_METHOD("get_max_terminal_scrollback_lines"), &WindowsHost::get_max_terminal_scrollback_lines);
    godot::ClassDB::bind_method(godot::D_METHOD("get_currently_selected_shell"), &WindowsHost::get_selected_shell);

    godot::ClassDB::bind_method(godot::D_METHOD("set_max_columns_per_line", "max_columns_per_line"), &WindowsHost::set_max_columns_per_line);
    godot::ClassDB::bind_method(godot::D_METHOD("set_max_history_size", "new_size"), &WindowsHost::set_max_history_size);
    godot::ClassDB::bind_method(godot::D_METHOD("set_max_terminal_scrollback_lines", "new_size"), &WindowsHost::set_max_terminal_scrollback_lines);
    godot::ClassDB::bind_method(godot::D_METHOD("set_currently_selected_shell", "new_shell_name"), &WindowsHost::set_selected_shell);

    godot::ClassDB::add_property("WindowsHost",
        godot::PropertyInfo{godot::Variant::INT, "max_columns_per_line", godot::PROPERTY_HINT_RANGE, "100, 500, 5"},
        "set_max_columns_per_line", "get_max_columns_per_line");
    godot::ClassDB::add_property("WindowsHost",
        godot::PropertyInfo{godot::Variant::INT, "max_history_size", godot::PROPERTY_HINT_RANGE, "100, 500, 5"},
        "set_max_history_size", "get_max_history_size");
    godot::ClassDB::add_property("WindowsHost",
        godot::PropertyInfo{godot::Variant::INT, "max_scrollback_size", godot::PROPERTY_HINT_RANGE, "100, 35000, 100"},
        "set_max_terminal_scrollback_lines", "get_max_terminal_scrollback_lines");
    godot::ClassDB::add_property("WindowsHost",
        godot::PropertyInfo{godot::Variant::STRING, "currently_selected_shell", godot::PROPERTY_HINT_NONE, ""},
        "set_currently_selected_shell", "get_currently_selected_shell");
}

void WindowsHost::_notification(int p_what) {
    switch (p_what) {
        case NOTIFICATION_WM_CLOSE_REQUEST:
        case NOTIFICATION_PREDELETE:
        case NOTIFICATION_EXIT_TREE:
            endTerminal();
            break;

        default: break;
    }
}

void WindowsHost::_validate_property(godot::PropertyInfo &p_property) const {
    if (p_property.name == godot::StringName("amount_to_darken_non_bold_colors") || p_property.name == godot::StringName("max_columns_per_line") ||
        p_property.name == godot::StringName("max_history_size") || p_property.name == godot::StringName("max_scrollback_size") ||
        p_property.name == godot::StringName("currently_selected_shell")) {

        if (running) p_property.usage |= godot::PROPERTY_USAGE_READ_ONLY;
        else p_property.usage &= ~godot::PROPERTY_USAGE_READ_ONLY;
        }
}

void WindowsHost::startTerminal(){
    if (running) return;
    if(!CreatePipe(&child_stdin_read, &parent_stdin_write, &sa, 0) ||
       !CreatePipe(&parent_stdout_read, &child_stdout_write, &sa, 0)){
        return;
    }
    HRESULT hr = CreatePseudoConsole(size, child_stdin_read, child_stdout_write, 0, &hPC);
    if (FAILED(hr)) {
        return;
    }
    ZeroMemory(&si, sizeof(si));
    si.StartupInfo.cb = sizeof(si);
    InitializeProcThreadAttributeList(NULL, 1, 0, &attrSize);
    si.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)HeapAlloc(GetProcessHeap(), 0, attrSize);
    if (!si.lpAttributeList){
        godot::UtilityFunctions::printerr("Failed to allocate memory, HeapAlloc() -> Failed");
        return;
    }
    if (!InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &attrSize)){
        godot::UtilityFunctions::printerr("InitializeProcThreadAttributeList() -> Failed");
        return;
    }
    if(!UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, hPC, sizeof(hPC), NULL, NULL)){
        godot::UtilityFunctions::printerr("UpdateProcThreadAttribute() -> Failed");
    }
    if (NocaseCMP(getValidShells(), selectedShell) == false) {
        selectedShell = R"(C:\Windows\System32\WindowsPowerShell\v1.0\powershell.exe)";
        godot::UtilityFunctions::printerr("Shell path not found, reverting to base powershell");
    }
    const auto shell = static_cast<std::string>(selectedShell.utf8().get_data()); // Incredibly scuffed however it will suffice
    if(!CreateProcessW(
        std::wstring(shell.begin(), shell.end()).c_str(),
        NULL,
        NULL, NULL,
        TRUE,
        EXTENDED_STARTUPINFO_PRESENT,
        NULL,
        NULL,
        &si.StartupInfo,
        &pi)){
        godot::UtilityFunctions::printerr("CreateProcessW() -> Failed");
        return;
    }
    CloseHandle(child_stdin_read);
    CloseHandle(child_stdout_write);

    running = true;
    notify_property_list_changed(); // Tell the engine properties cannot be modified
    loadHistory(selectedShell);
}

void WindowsHost::endTerminal(){
    if (!running) return;
    running = false;
    ClosePseudoConsole(hPC);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    DeleteProcThreadAttributeList(si.lpAttributeList);
    HeapFree(GetProcessHeap(), 0, (LPVOID)si.lpAttributeList);
    CloseHandle(parent_stdin_write);
    CloseHandle(parent_stdout_read);
    notify_property_list_changed(); // Tell the engine properties can be modified
}

void WindowsHost::writeToTerminal(const godot::String &text){
    if (parent_stdin_write == nullptr) return;
    const godot::String full_input = text + godot::String::chr('\r');
    const std::string utf8_input = full_input.utf8().get_data();


    if (text.to_lower() == "exit") {
        endTerminal();
        segments.clear();
        clear();
        return;
    }

    DWORD written = 0;
    BOOL success = WriteFile(
        parent_stdin_write,
        utf8_input.c_str(),
        (DWORD)utf8_input.size(),
        &written,
        NULL
    );

    if (!success) godot::UtilityFunctions::printerr("WriteFile() -> Failed");
}

godot::String WindowsHost::readFromTerminal() const {
    if (parent_stdout_read == NULL || !running) return "";
    DWORD bytes_available = 0;
    if (!PeekNamedPipe(parent_stdout_read, NULL, 0, NULL, &bytes_available, NULL)) return "";
    if (bytes_available == 0) return "";

    DWORD read = 0;
    CHAR buf[8192]; // 8KB read buffer(for ReadFile()), in order not to spike frame rate

    BOOL success = ReadFile(parent_stdout_read, buf, sizeof(buf) - 1, &read, NULL);
    if (!success || read == 0) return "";

    buf[read] = '\0';

    return godot::String::utf8(buf);
}


void WindowsHost::_ready() {
    if (godot::Engine::get_singleton()->is_editor_hint()) {
        set_process(false);
        return;
    }

    clear();
    set_focus_mode(FOCUS_ALL);
    set_selecting_enabled(true);
    set_context_menu_enabled(true);
    set_emoji_menu_enabled(false);
    set_shortcut_keys_enabled(false);
    set_drag_and_drop_selection_enabled(false);
    set_middle_mouse_paste_enabled(false);
    set_empty_selection_clipboard_enabled(false);
    set_process(true);

    auto menu = get_menu();
    // Why is the windows context menu different, I don't know, don't ask me
    menu->set_item_count(menu->get_item_index(MENU_SELECT_ALL) + 1);
    menu->remove_item(menu->get_item_index(MENU_EMOJI_AND_SYMBOL));
    menu->remove_item(menu->get_item_index(MENU_CUT));

    highlighter.instantiate();
    this->set_syntax_highlighter(highlighter);
    font = get_theme_font("font", "TextEdit");

    startTerminal();
}

void WindowsHost::_exit_tree(){
    endTerminal();
}

void WindowsHost::_gui_input(const godot::Ref<godot::InputEvent> &event) {
    const godot::Ref<godot::InputEventKey> key_event = event;
    if (!key_event.is_valid() || !key_event->is_pressed()) return;
    if (!has_focus()) return;
    const int keycode = key_event->get_keycode();
    if (keycode == godot::KEY_PAGEUP || keycode == godot::KEY_HOME) return;
    if (keycode == godot::KEY_C && key_event->is_ctrl_pressed()) {
        if (!isAfterReadOnlyText()) {
            if (has_selection()) deselect();
            clampCaret();
        }
        DWORD written = 0;
        char ctrlC = 0x03;
        WriteFile(parent_stdin_write, &ctrlC, 1, &written, nullptr);

        input = "";
        accept_event();
        return;
    }
    if (!isAfterReadOnlyText() && !isNavigationKey(key_event)) {
        if (has_selection()) deselect();
        clampCaret();
        accept_event();
        return;
    }
    if (keycode == godot::KEY_ENTER) {
        if (!input.strip_edges().is_empty()) {
            history.push_back(input);
            history_index = static_cast<int32_t>(history.size());
        }
        remove_text(input_start_line_col.x, input_start_line_col.y, get_line_count() - 1, static_cast<int32_t>(get_line(get_line_count() - 1).length()));
        writeToTerminal(input);
        input = "";
        accept_event();
        return;
    }
    if (keycode == godot::KEY_UP) {
        if (history.is_empty()) {accept_event(); return;}
        if (history_index == history.size()) history_temp = input;
        history_index = std::max(0, history_index - 1);
        input = history[history_index];
        remove_text(input_start_line_col.x, input_start_line_col.y, get_line_count() - 1, static_cast<int32_t>(get_line(get_line_count() - 1).length()));
        insert_text(input,input_start_line_col.x, input_start_line_col.y);
        accept_event();
        return;
    }
    if (keycode == godot::KEY_DOWN) {
        history_index = std::min(static_cast<int32_t>(history.size()) , history_index + 1);
        if (history_index == history.size()) input = history_temp;
        else if (history_index < history.size()) input = history[history_index];
        remove_text(input_start_line_col.x, input_start_line_col.y, get_line_count() - 1, static_cast<int32_t>(get_line(get_line_count() - 1).length()));
        insert_text(input,input_start_line_col.x, input_start_line_col.y);
        accept_event();
        return;
    }
    if (keycode == godot::KEY_BACKSPACE) {
        const int32_t rel = getRelativeCaretIndex();
        if (key_event->is_ctrl_pressed() || rel <= 0) {
            accept_event();
            return;
        }
        if (has_selection()) deselect();
        input = input.substr(0, rel - 1) + input.substr(rel);
    }
    if (keycode == godot::KEY_DELETE) {
        const int32_t rel = getRelativeCaretIndex();
        if (key_event->is_ctrl_pressed() || rel >= input.length()) {
            accept_event();
            return;
        }
        if (has_selection()) deselect();
        input = input.substr(0, rel) + input.substr(rel + 1);
    }
    if (!key_event->is_ctrl_pressed() && !key_event->is_alt_pressed()) {
        const char32_t unicode = key_event->get_unicode();
        if (unicode == 0) return;
        if (has_selection()) deselect();
        const int64_t rel = getRelativeCaretIndex();
        input = input.substr(0, rel) + godot::String::chr(unicode) + input.substr(rel);
    }
}

void WindowsHost::_process(double p_delta) {
    if (godot::Engine::get_singleton()->is_editor_hint()) return;

    const auto res = readFromTerminal();

    godot::String frame_text{""};

    getHighlighting(res, frame_text);

    if (frame_text.is_empty()) return;

    set_caret_line(get_line_count() - 1);
    set_caret_column(static_cast<int32_t>(get_line(get_line_count() - 1).length()));
    insert_text_at_caret(frame_text);

    if (const int excess = get_line_count() - static_cast<int>(segments.capacity()); excess > 0) {
        remove_text(0, 0, excess, 0);
        highlighter->clear_highlighting_cache();
        center_viewport_to_caret();
    }

    set_caret_line(get_line_count() - 1);
    set_caret_column(static_cast<int32_t>(get_line(get_line_count() - 1).length()));
    input_start_line_col = {get_line_count() - 1, static_cast<int32_t>(get_line(get_line_count() - 1).length())};
    queue_redraw();
}

void  WindowsHost::_draw() {
    if (godot::Engine::get_singleton()->is_editor_hint()) return;

    if (segments.empty()) return;

    if (font.is_null()) {
        font = get_theme_font("font", "TextEdit");
        return;
    }

    const int first_visible = get_first_visible_line();
    const int last_visible = first_visible + get_visible_line_count();

    const int font_size = get_theme_font_size("font_size", "TextEdit");
    const int cell_width = static_cast<int>(font->get_char_size('W', font_size).x);

    for (int line = first_visible; line < last_visible; line++) {
        if (line >= segments.size()) continue;
        for (const auto &seg : segments[line]) {
            if (!seg.hasBg) continue;
            const int char_column = godot::Math::max(0 , seg.starting_column);
            const godot::Rect2i rect = get_rect_at_line_column(line, char_column + 1); // EDIT: columns in get_rect_at_line_column() are 1-indexed however I store them as 0-indexed
            const godot::Rect2i drawRect{rect.position, godot::Size2i{static_cast<int>(cell_width * (seg.length + 1)), rect.size.height}};
            draw_rect(drawRect, godot::Color::hex(seg.bg_color << 8 | 0xFF));
        }
    }
}

void WindowsHost::_paste(int32_t p_caret_index) {
    const godot::String pastedText = godot::DisplayServer::get_singleton()->clipboard_get();
    if (pastedText.is_empty()) return;
    if (has_selection()) deselect();
    if (!isAfterReadOnlyText()) {
        clampCaret();
        accept_event();
    }

    const int32_t rel = getRelativeCaretIndex();
    input = input.substr(0, rel) + pastedText + input.substr(rel);
    insert_text_at_caret(pastedText);
}

LineRingBuffer& WindowsHost::getSegments() {return segments;}
#endif