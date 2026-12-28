# CAD

![Exploded view of the stand](../docs/images/cad_exploded.jpg)

The renders use the real part shapes and positions from the SolidWorks assembly. The bearing, amplifier and touch board are simplified stand-ins, and the side arms are only shown on the module views.

The pictures of the stand in use are mock-ups. The phone, makeup, stationery, jewellery and ornaments were modelled for the render and are not part of this project.

The parts were made in SolidWorks 2025. The full assembly is not included because it contains models made by other people ([listed here](../REFERENCES.md#cad-models-of-bought-parts)). SolidWorks may say it can't find `Assem3` when you open a part. The part still opens.

## Files

| Print file | SolidWorks part | What it is | Size, mm |
| --- | --- | --- | --- |
| `print/module_body.3mf` | `Part36Tolerance.SLDPRT` | Robot module: front panel, phone slot and two pots | 100 × 105 × 101 |
| `print/module_plate.3mf` | `Part1New.SLDPRT` for the tray | Slicer project with the body, drawer unit and electronics tray. The tray slides in from the back and holds the speakers. | Tray 80 × 37 × 97 |
| `print/drawer_unit.3mf` | `Modular2.SLDPRT` | Right-hand unit that the drawers slide into | 206 × 100 × 100 |
| `print/drawers.3mf` | `Part24.SLDPRT` | Two interlocking drawers with knobs | 174 × 59 × 117 |
| `print/brush_pot_and_base.3mf` | `Modular.SLDPRT` | Left-hand brush pot and the base under the tray | 243 × 175 × 105 |
| `print/tray_bottom.3mf` | `Part.SLDPRT` | Lower tray and post, with a pocket underneath for the 608ZZ bearing | 170 × 170 × 112 |
| `print/tray_top.3mf` | `Part2.SLDPRT` | Upper tray, fits on the post | 170 × 170 × 23 |
| `print/arm.3mf` | `Hand1.SLDPRT` | One of the robot's removable arms, print two | 9 × 20 × 47 |

Some parts were changed after their last export. If a SolidWorks part and its print file differ, use the print file.

![The module with its arms, and the two drawers](../docs/images/printed_parts.jpg)

## Printing

The slicer projects were set up for an Elegoo Centauri Carbon 2: PLA, 0.4 mm nozzle, 0.2 mm layers, 15% infill, with supports. Check the orientation of the other files in your slicer before printing.
