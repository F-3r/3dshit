## Reference reconstruction

[reference-rover.3dshit](reference-rover.3dshit) is a standalone reconstruction
of the isolated picture. Its [1360 × 1140 render](../../test-results/rover/reference-build/point-light/reference-rover.png)
uses the final camera. The eight square captures use a wider fixed frame.

The visible reference spans roughly x 60–1316 and y 27–1118. Relative to
that rectangle, the near hubs sit at (7%, 66%) and (35%, 85%). Tires span
33% of the height, the shell spans about 66% of the width, and the rack
spans 53%. The beacon, lamp, elbow and tip sit near (32%, 4%), (61%, 64%),
(82%, 48%) and (99%, 78%).

The initial 2.18 wheelbase compressed the side profile. This version uses
2.50 with 1.84 tires, a 3.70 shell and a 2.62 tray. Centered frustums
closed the axle and drill gaps seen in the level blockout. The elbow at
(0.55, 2.93, 2.83) carries a 2.095 spindle ending near (0.55, 1.58, 4.43).
The 315° render keeps equal wheel sizes and gives slightly less vertical
hub separation than the painting. The rear lights and mirrored suspension
are inferred. The [first render](../../test-results/rover/reference-build/reference-rover.png)
used stacked lens colors. The updated version uses emissive surfaces and
a depth-tested bloom mask. Its scale-aware beveled boxes replace the
multi-piece hull and case extrusions. Directional shadows and ambient
occlusion shade the joints and spaces between cargo. The camera and image
dimensions are unchanged. The [eight updated directions](../../test-results/rover/reference-build/point-light/directions/)
use the same settings as the portrait with wider framing.

### Tire shoulders and lamp spill

The [earlier lighting pass](../../test-results/rover/reference-build/lighting/reference-rover.png)
used straight-sided tires. Each new tire has a 32-sided beveled cylinder
with five segments around each rim, a rounded sidewall, and sixteen pairs
of tread shoulders angled at 57°. The central pads reach radius 0.92.

The lamp component places an amber point light 0.37 units forward of
its origin. Its intensity is 5.5 and its range is 1.08 world units.
The [comparison without the point light](../../test-results/rover/reference-build/point-light/bloom-only.png)
keeps the same lens emission and bloom so you can see the difference on
the bumper and surrounding body panels. Only the sun casts shadows.
