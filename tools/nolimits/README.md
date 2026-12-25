# NoLimits 2 → LiquidFVD train values

`LiquidFVDTrainInfo.nlvm` measures the first train of a NoLimits 2 coaster and prints its
length (cars x car spacing, buffer to buffer) - the value for LiquidFVD's Track Properties >
*Train length*. Save it there as a preset once per train type.

1. In NoLimits 2: Coaster Properties > Scripts > Add, pick `LiquidFVDTrainInfo.nlvm`.
2. Start Play mode with the train in the station (straight track gives exact values).
3. Read the train length in the message window and enter it in LiquidFVD.

The NoLimits scripting API gives car and bogie positions, but no car width or mass. NoLimits'
physics does not use the mass either: friction and air resistance are per mass, which is why
LiquidFVD only needs the friction and air resistance values (see the Track Properties).
