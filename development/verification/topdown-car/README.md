# Top-down car sprite set

These are transparent 256×256 PNG exports of `development/verification/topdown-car/topdown-car.3dshit`.
The camera is orthographic with a 65° elevation. The car is authored facing
`+z`, and the captures rotate the camera around the car in 45° steps:

| File | Camera yaw |
| --- | ---: |
| `capture-000.png` | 0° |
| `capture-001.png` | 45° |
| `capture-002.png` | 90° |
| `capture-003.png` | 135° |
| `capture-004.png` | 180° |
| `capture-005.png` | 225° |
| `capture-006.png` | 270° |
| `capture-007.png` | 315° |

The `manifest.json` file records the renderer capture metadata. `final.png`
is the final authored camera state, matching the last checkpoint.
