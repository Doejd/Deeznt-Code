extends LineEdit
@onready var terminal = $"../../../../../../Editor_Container/VSplitContainer".find_child("*Host")
@onready var control = $"../../../../../.."

func _ready() -> void:
	control.connect("emit_setting", _on_emit_setting)

func _on_restart_terminal_set_new_terminal_properties() -> void:
	terminal.set("currently_selected_shell", text)
	control.SettingManager.terminal_map.currently_selected_shell = text
	
func _on_emit_setting(_should_load_last_project : Variant) -> void:
	var property = terminal.get("currently_selected_shell")
	if property == null: return
	if control.SettingManager.terminal_map.has("currently_selected_shell"): 
		text = control.SettingManager.terminal_map.currently_selected_shell
	terminal.set("currently_selected_shell", text)
