# Shared equipment collection

The player requested that all recovered gear be available across the four
characters. A bow recovered by Hecate can be equipped by Atalanta in the sanctuary.
The collection shows all weapon families; incompatible weapons use the existing
dimmed presentation and explain their character restriction when equipped.

Save version 10 has one canonical `Account.Inventory`. Characters retain their
own equipped GUIDs, XP, talents, blessing upgrades and pending paid forge choices.
One accessory can be referenced by multiple character loadouts without creating
additional owned items. Favorites, locks and accepted forge changes update that
same item for every character. Salvage is blocked while any character has the
item equipped or has a paid forge offer for it. A new forge payment is blocked
while any existing paid offer remains unresolved.

Version 5 through 9 migrations validate and transfer the exact old item records
from every character into the shared collection. The legacy character inventory
property remains readable for migration and is empty in new saves. Item IDs,
affixes, rarity, names, flags and forge history are preserved. Existing equipped
references stay in place. Version 9 retains permanent XP and talent allocations;
older supported versions still perform their already-established talent and
difficulty migration before the inventory transfer. Invalid or conflicting
records reject migration and protect the original file. The existing verified
byte-for-byte backup and atomic commit path also covers version 9.

New recovered gear joins the account once at run completion, with the existing
run receipt preventing duplicate payment or item restoration after salvage.
Permanent XP still goes to the character that played the run. Editing loadouts
and crafting remain restricted to the sanctuary. Browsing another character
uses a fresh detached view of the shared collection and does not switch the
played character. Unvisited characters' starting equipment is committed only
when that character is selected or a deliberate character transaction succeeds.

Validation is covered by the shared-gear transaction and version-nine migration
tests, the existing equipment/forge/persistence tests, and the copied-profile
migration audit. Runtime results are recorded with the current build validation.
