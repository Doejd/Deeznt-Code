extends HSlider
@onready var terminal = $"../../../../../../Editor_Container/VSplitContainer".find_child("*Host")
@export var modifies_property : String = ""

func _on_restart_terminal_set_new_terminal_properties() -> void:
	if terminal.get(modifies_property) == null: return
	terminal.set(modifies_property, value)
	# Setting Manager needed
