# 0007 — The body z axis points to the nose

- Status: Accepted
- Date: 2026-11-01

## Context

The spec defined the body frame with x toward the nose. It came from the initial plan, with no written justification,
and most likely followed the aeronautical convention, where x points forward.

This rocket, though, leaves vertically from a rail. With x toward the nose, its axes do not match the world's while it
is on the rail, and one more conversion was needed: the viewer used its own frame with x up.

## Decision

- **Body frame:** z along the longitudinal axis, toward the nose. x and y complete the right-handed triad.
- **World frame:** z up, the same as the body on the rail. x and y are horizontal and are the body's at launch. They do
  not point to any cardinal direction, because there is no compass.
- **3D viewer:** uses these same axes in its scene, so it converts nothing.

## Consequences

- **At rest on the rail:** the measured acceleration is +1 g in z, and the attitude is the identity rotation.
- **Rotations:** roll is the rotation about z. Tilting the nose is rotating about x or y.
- **Literature:** formulas written with x forward, such as those of some estimators (stage 4), have to be adapted to
  these axes. Only the notation changes, not the physics.
- **Earlier logs:** the bytes and the format do not change, but `mount` now reads differently. There were only simulated
  logs, which have to be generated again.
- **No effect on the flight decisions:** the state machine uses the magnitude of the acceleration, which does not depend
  on the axes.
- **The real mounting is missing:** `mount` is `"+X+Y+Z"` for now. It means the sensor's Z axis points to the nose, that
  is, the module is perpendicular to the rocket's axis. It has to be adjusted once it is decided how it is mounted, and
  then it is also worth defining where x and y point relative to the rocket, for example relative to a fin.
