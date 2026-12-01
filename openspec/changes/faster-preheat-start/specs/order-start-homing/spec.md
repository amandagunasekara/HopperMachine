# Spec Delta

## Purpose

Defines how an order's first carousel movement may overlap the lid homing that runs on the first order after power-on, so the order starts sooner without moving the carousel while the lid could still touch the pans.

## ADDED Requirements

### Requirement: Start carousel motion during lid homing once the lid is clear
On the first order after power-on, when the lid homing sequence runs, the system MUST NOT keep the carousel waiting for homing to finish. It MUST start the order's first carousel movement during homing once both of these are true:
- At least 2 seconds of active homing time have elapsed.
- The lid is clear of the pans. It is clear when the upper limit switch was already engaged when homing began, or when the lid has travelled upward by at least the closed-to-open distance (2,550 steps) since homing began.

The first carousel movement is the fresh P0 notch search when preheating is enabled, or the first production station move when preheating is bypassed. The lid and the carousel MUST then move together until each finishes. The system MUST NOT start a preheat dwell, close the lid, or begin the pour sequence until lid homing and its move to the standby position have completed successfully. Pause, stop, emergency stop, and faults MUST stop both axes, as they do for each axis today. A lid homing timeout MUST stop the carousel and raise the existing homing fault. Orders after the first, which only move the lid to its open position, MUST keep their current order.

#### Scenario: Carousel starts after 2 s once the lid has risen enough
- **WHEN** the first order after power-on starts with the lid fully down, and homing has run for 2 seconds
- **THEN** the carousel does not start until the lid has risen at least 2,550 steps
- **AND** it then starts its first movement while the lid keeps homing

#### Scenario: Lid already at the top
- **WHEN** the upper limit switch is engaged as homing begins
- **THEN** the carousel starts its first movement once 2 seconds of homing have elapsed

#### Scenario: Preheat waits for the lid
- **WHEN** the P0 notch is validated before lid homing has finished
- **THEN** the first preheat dwell begins only after lid homing and its standby move complete

#### Scenario: Homing fault during overlap
- **WHEN** lid homing times out while the carousel is moving
- **THEN** the carousel stops and the existing lid-homing fault is raised

#### Scenario: Pause during overlap
- **WHEN** the operator pauses while both the lid and the carousel are moving
- **THEN** both axes stop, and resume continues both until each finishes

#### Scenario: Later orders unchanged
- **WHEN** an order starts after the lid has already been homed since power-on
- **THEN** the lid moves to its open position first, as before, and the carousel then starts
