# NoLimits 2 → LiquidFVD train values

`LiquidFVDTrainInfo.nlvm` measures the first train of a NoLimits 2 coaster and prints the
number of cars and the car spacing (centre to centre) - the two values LiquidFVD uses for the
train length (Track Properties: *Cars per train*, *Car spacing*).

1. In NoLimits 2: Coaster Properties > Scripts > Add, pick `LiquidFVDTrainInfo.nlvm`.
2. Start Play mode with the train in the station (straight track gives exact values).
3. Read the values in the message window and enter them in LiquidFVD.

The NoLimits scripting API gives car and bogie positions, but no car width or mass. NoLimits'
physics does not use the mass either: friction and air resistance are per mass, which is why
LiquidFVD only needs the friction and air resistance values (see the Track Properties).
