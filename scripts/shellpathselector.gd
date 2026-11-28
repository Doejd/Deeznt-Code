extends LineEdit
@onready var terminal = $"../../../../../../Editor_Container/VSplitContainer".find_child("*Host")

func _on_restart_terminal_set_new_terminal_properties() -> void:
	terminal.set("currently_selected_shell", text)
