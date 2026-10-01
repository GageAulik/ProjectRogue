# Mourning Causeway progression

Chapter III uses the stable map ID `MourningCauseway` and unlocks account-wide after an Ashen Dunes victory. Existing valid Talos victory quest receipts also establish the unlock. A Shores victory alone unlocks only the Dunes.

The embark panel offers all three maps in chapter order, shows locked choices and explains the next required victory. The new chapter is a 30-minute descent with Aeacus as its final guardian. Run reports identify the Mourning Causeway explicitly.

## Achievements

The chapter appends category 7 after the existing chapter categories; character categories remain first. Navigation continues to use the existing chapter window, keyboard/controller ordering and overflow controls. No prior category, quest, character or achievement ID changes.

Sixteen map-scoped objectives cover Aeacus, victories with all four characters, 20/25/30-minute survival, one/all three memorial braziers, all three funerary alcoves, the Silent Watch guardian trial, six collected Power Scrolls and six acquired Powers, both collected Divine Sparks, four scheduled Scroll champions, and victory with five difficulty ranks.

Progress reads durable world/reward receipts. Spending a Divine Spark does not undo its collection. Ordinary elite deaths cannot count as scheduled Scroll champions. Survival and discoveries can complete before the run ends; victory objectives require the actual final result. Other maps cannot advance these objectives.

The bridge-shaped board begins with one random, persisted objective in its center. Hidden objectives remain earnable; completing one reveals it and its immediate cardinal neighbors. Existing reward rules remain one-time obols and +0.25% run XP per completed quest.

## Save compatibility

Board-set revision 2 adds Chapter III without changing the prior boards' layout revision 1. An intact revision-1 save is validated against its original fifteen boards, then receives only the new board. Existing seeds, starters, tile positions, progress, completed rewards and achievement delivery receipts are preserved. The profile loader backs up the original revision and persists the appended board, so reloading cannot reroll it.

Missing/corrupt old boards, unknown future revisions and unknown map identities remain errors; the migration does not silently replace them. New quest metric values append after all prior persisted indices.

Focused automation is under `ProjectRogue.Causeway.Quests` and the existing `ProjectRogue.Quests` board/navigation suites. Test definitions cover migration, hidden completion, immediate discovery, map scope, all sixteen objective paths, one-time rewards and the Dunes-victory unlock. Results are recorded by the coordinated validation run.
