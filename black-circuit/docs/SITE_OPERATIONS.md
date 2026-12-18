# Site-19 operations: how the site should run

How Black Circuit's site would work if it followed the Foundation's own
documents. It covers both games (Site Director and Black Circuit 3D) and is the
rulebook their shared core (`core/bc_core.c`) should move toward.

Each rule is marked by where it comes from:

- **[Wiki]**: the SCP Wiki (CC BY-SA 3.0), read December 2026. That covers the
  object articles below, *Security Clearance Levels*, *Object Classes*,
  *Task Forces* and *Secure Facilities Locations*.
- **[CB]**: *SCP - Containment Breach*, not the wiki. Tesla gates, Gate A and
  Gate B, the "femur breaker" name and the warheads come from there.
- **[Game]**: our own, where the documents say nothing or a game needs a
  number.

**Time.** The documents use real weeks; the game runs about 30 days in a
campaign. **One documented week counts as one game day**, so "bi-weekly"
means every 2 days and "every three months" every 13 days. One tick is 10
game minutes, as now.

---

## 1. Chain of command

| Who | Clearance | Role at the site |
|---|---|---|
| O5 Council (13 members) | 5 | Sets policy, approves the dangerous things, sends MTF. Never on site. **[Wiki]** |
| Site Director (the player in Site Director) | 4 | Highest rank on site. Department heads report to the Director, who reports to the O5. **[Wiki]** |
| Security Director, MTF commanders | 4 | Run security and the task forces on site. **[Wiki]** |
| Senior researchers, security officers, response teams, MTF operatives | 3 | **[Wiki]** |
| Researchers, containment specialists, field agents | 2 | **[Wiki]** |
| Janitors, clerks, logistics | 0-1 | **[Wiki]** |
| D-Class | none | Expendable; handle the most dangerous anomalies. **[Wiki]** |

Clearance is **need to know**: a level doesn't open everything at that level
**[Wiki]**. In play this means two things:

- **Keycards** **[Game]**. Every door has a level, and a card opens that
  level and below. Office doors are 1, ordinary cells and labs 2, Keter
  chambers and the armory 3, the Director's office and the warheads 4.
  D-Class carry no card, so they only go where someone takes them.
- **Approvals** come from the right level (section 4).

Personnel classes **[Wiki]**:
- **A**: never near anomalies (the O5).
- **B**: only near objects that are cleared.
- **C**: most staff.
- **D**: D-Class.
- **E**: anyone exposed to an anomaly. They go into quarantine at the
  Medical Bay and are cleared before going back to work. This one becomes a
  rule: exposed staff are Class E until Medical clears them.

---

## 2. The departments and what they do all day

- **Security** **[Wiki]**: "maintaining physical and information security,"
  the first line of defence against outside forces.
  - Posts: two at the SCP-914 chamber, two outside SCP-035, and the
    checkpoints.
  - Patrols, D-Class escorts, and answering alarms.
  - In Black Circuit 3D, this is the player.
- **Tactical response teams** **[Wiki]**: heavily armed teams stationed on
  site. This is the existing RESPOND order.
- **Containment specialists** **[Wiki]**: build and maintain containment and
  move anomalies. "These are not combat personnel." **New unit type** (now it
  is researchers doing upkeep). They run the upkeep jobs in section 3.
- **Researchers** **[Wiki]**: run the tests and write them up.
- **Medical** **[Game]**:
  - heals the wounded (as now);
  - clears Class E staff;
  - does the psychological checks the documents ask for after SCP-012 and
    SCP-035;
  - keeps the "trained psychologist" that SCP-035 needs on site **[Wiki]**.
- **D-Class** **[Wiki]**: live in the cells and never walk alone. Escorts are
  already in the game. The Director orders more as they run short (as now,
  HIRE).
- **MTF** **[Wiki]**: called in when "standard protocols fail" (section 6).

---

## 3. Containment, object by object

Each entry lists the cell, the staffing rule, the upkeep, the testing rule,
and what happens on a breach. A "gives" line says what the rule does in the
game.

### SCP-173: Euclid
- **Cell.** A locked container, relocked behind every entry **[Wiki]**.
- **Entry: the three-person rule.** "No fewer than 3 may enter." Two keep
  eye contact at all times and warn each other before blinking **[Wiki]**.
- **Upkeep.** The enclosure is cleaned every 2 days ("bi-weekly"): three
  people go in, one cleans, two watch **[Wiki]**. Scraping from an empty cell
  is normal **[Wiki]**.
- **Gives.** A cleaning job that needs exactly that crew. In practice the
  three in the cell are D-Class (they are the ones in direct danger), with a
  guard covering them from the door:
  - Fewer than three in the cell, so nobody watching while one moves, means
    173 kills someone and can get out.
  - Skipping the job wears the cell down (integrity, as now).
  - In 3D the player can be one of the watchers, with the blink meter.
- **Breach.** It kills by "snapping the neck at the base of the skull."
  Staff follow "Class 4 hazardous object" procedures **[Wiki]**.
  Recontainment is not written down; we keep **[Game]**: MTF hold it in
  sight for three ticks, then return it.

### SCP-049: Euclid
- **Cell.** A "Standard Secure Humanoid Containment Cell" at Site-19, in
  Research Sector-02, with an in-chamber emergency system **[Wiki]**.
- **Moving it.** Sedate it first, then use a restriction harness with
  "no fewer than two armed guards" **[Wiki]**. Carrying a downed 049 already
  needs two guards; sedation now also comes first.
- **Upkeep.** A recently dead large animal is delivered every 2 days
  **[Wiki]**. Corpses it works on are incinerated **[Wiki]**. Lavender calms it
  **[Wiki]**. Missing a delivery raises its agitation, and so the breach risk
  **[Game]**.
- **Testing.** A standing order now forbids staff interaction, corpses for
  surgery and human subject requests until consensus **[Wiki]**. So **there
  are no SCP-049 tests on the board**; interviews only.
- **Breach.** Once calmed, it "will return to containment with little
  resistance" **[Wiki]**. We keep **[Game]**: shoot it down (it is knocked
  out, not killed), sedate it, and two guards carry it back. A staff member
  who doesn't use the emergency system when 049 turns violent dies **[Wiki]**,
  so cell entries need a guard at the panel.

### SCP-106: Keter
- **Cell.** Forty sealed layers of lead-lined steel, held off every surface
  by electromagnets. A second area has sixteen cells with floodlights that
  fire with no human involvement. Under watch all day **[Wiki]**.
- **Staff.** No physical interaction without a two-thirds O5 vote. Staff
  stay 60 m away **[Wiki]**. No tests, unless the O5 vote for one (rare, at a
  price).
- **Upkeep.** Corrosion within 200 m is reported to Site Security. Review
  every 13 days, and after any breach **[Wiki]**. **Gives** a monthly
  inspection job; corrosion marks on rooms show where it has been.
- **Signs.** Any drop in activity "is a luring tactic" **[Wiki]**. A quiet
  106 is a warning, not a relief.
- **Breach.** Anyone taken is "missing/KIA. No recovery attempts" **[Wiki]**.
  Bullets do nothing (as now). The floodlights drive it off **[Wiki]**, so
  lit rooms repel it **[Game]**.
- **Recontainment: the Recall Protocol** **[Wiki]**. SCP:CB calls its
  machine the femur breaker **[CB]**. In the game it becomes one procedure,
  ordered by the Director or requested over the radio by a guard:
  1. A lure subject (a D-Class) is brought to the recall chamber under
     escort.
  2. The subject is injured and the sound goes out over the site's speakers.
  3. 106 comes to the chamber and is sealed in.
  4. If it hasn't come, the procedure repeats at 20-minute intervals (two
     ticks), and more than one subject may be used **[Wiki]**.

  Every subject costs reputation and a D-Class **[Game]**. Nothing is shown;
  the game only says the procedure ran.

### SCP-939: Keter
- **Cells.** Two chambers, 1163-A and 1163-B, each 10 x 10 x 3 m. Reinforced
  concrete, negative pressure, and entry through a decontamination chamber
  and gas-tight doors. Ballistic glass behind a 100 kV electrified mesh
  **[Wiki]**.
- **Staff.** Level 4 and hazmat gear **[Wiki]**. Non-D-Class staff wear two
  pulse monitors; if both go flat, the wearer is presumed dead and **a breach
  is declared automatically** **[Wiki]**. **Gives** an automatic alarm with
  no delay when 939 kills someone.
- **Upkeep.** Cells are cleaned every 2 days, with the specimens moved to the
  other cell and that cell's door and window inspected **[Wiki]**. **Gives**
  a two-cell rotation job; a botched move is a breach chance.
- **Testing.** Heavy sedation first **[Wiki]**.
- **Breach.** Captured specimens carry tracking implants **[Wiki]**, so a
  loose 939 always shows on the map, unlike 173 or 106 **[Game]**.
  Fluorescent lighting deters escape **[Wiki]**. It mimics voices on the radio
  (as now).

### SCP-008: Euclid
- **Storage.** A "Class V extreme biological hazard." Level 4 clearance to
  read its file **[Wiki]**.
- **Policy.** No evacuation procedure **[Wiki]**. Anyone leaving after
  exposure gets four months' quarantine **[Wiki]**.
- **Infection.** Symptoms within 3 hours; coma (which counts as death) about
  20 hours after the symptoms **[Wiki]**. Instances stop only to "significant
  cranial trauma" **[Wiki]**. SCP-500 cures it **[Wiki]**, but there is no 500
  on our site.
- **Breach.** "Incineration and irradiation measures shall be deployed"
  **[Wiki]**. The same happens on a power failure, or after **eight hours
  without communication** **[Wiki]**.
- **Gives** (done, step 7):
  - Infection runs on that clock: about 18 ticks to symptoms, then 120 ticks
    to turning. Those times fit the documents, but they are much slower than
    now, so the game may shorten them for pace **[Game]**.
  - DECON becomes **incineration** of the contaminated rooms. It kills
    everyone still inside, so you clear the rooms first.
  - MTF **Beta-7** "Maz Hatters" (biological hazards) is the call for an 008
    breach **[Wiki]**.
  - An outage that runs eight hours with 008 on site starts the automatic
    measures. That gives a second reason to fix the power **[Game]**.

### SCP-914: Safe
- **Cell.** Research cell 109-B. A clockwork machine with no electronics,
  wound by a key **[Wiki]**.
- **Staff.** "Two guard personnel on duty at all times." A guard is present
  for every test **[Wiki]**.
- **Testing.**
  - Each test needs a formal request.
  - Researchers must be Level 3, or supervised by a Level 3.
  - The guards get the full list of items to be tested. Any deviation ends
    the test and removes the staff.
  - No biological matter without the O5; no explosives on Rough.
  - Every test is logged.
  - Settings: Rough, Coarse, 1:1, Fine, Very Fine; each run takes 5 to 10
    minutes. **[Wiki]**
- **Gives.** The best test source on the board. Its tests list a setting and
  an item; a D-Class in the machine is an O5 request the Director can make,
  and usually regrets **[Game]**.

### SCP-079: Euclid
- **Room.** Double-locked. Power from a battery bank only, never "a phone
  line, network, or wall outlet." Nothing may be connected to it **[Wiki]**.
  Level 2 to enter **[Wiki]**.
- **Upkeep.** Its capabilities "must be monitored closely" **[Wiki]**. When it
  refuses to talk, wait 24 hours **[Wiki]**.
- **Gives:**
  - The breach becomes **a connection**: someone plugs it in (a CI mole or a
    careless test). Then it can open checkpoints and switch off teslas
    (as now).
  - The fix is to cut it off: a researcher in its room, as now. A daily check
    job keeps it isolated.

### SCP-012: Euclid
- **Cell.** Dark at all times. The score is in an iron-shielded box hung
  2.5 m from every surface **[Wiki]**.
- **Breach.** If light reaches it, the staff there are taken for a mental
  health screening and a medical **[Wiki]**.
- **Gives:**
  - A power or lighting fault in its room is an incident: staff nearby turn
    Class E.
  - Its "breach" is people walking toward it, not it moving **[Game]**.

### SCP-035: Keter
- **Cell.** A sealed glass case at least 10 cm thick, inside a steel, iron
  and lead-shielded room. The doors are triple-locked **[Wiki]**. Electronics
  and lights fail inside **[Wiki]**.
- **Staff.**
  - No fewer than two armed guards, and **guards may not enter the room**
    **[Wiki]**.
  - A psychologist on site, hazmat suits, and no touching **[Wiki]**.
  - More than three hours of exposure causes psychosis **[Wiki]**.
- **Upkeep.** The glass case is replaced every 2 days **[Wiki]**. Constant
  cleaning; the walls are replaced weekly **[Wiki]**.
- **Breach.** Anyone in contact with it while it has a host gets an immediate
  psychological evaluation **[Wiki]**.
- **Gives:**
  - Interviews are capped at three ticks a day per staff member.
  - A skipped case replacement drives the breach risk up fast. That makes it
    the Keter the Director can't ignore.

### Object classes in the game **[Wiki]**
Class means how hard something is to contain, not how dangerous it is
("Keter does not mean the SCP is dangerous"). So the class sets:
- the **upkeep load** and the cost of a skipped job: Safe small, Euclid
  steady, Keter heavy;
- the **approval level** for tests;
- the **research value** of tests.

---

## 4. Testing: the paperwork

**[Wiki]** for the rules each object sets; **[Game]** for the pipeline.

1. **Request.** A researcher files it from the TESTS board: SCP, procedure,
   subjects, staff.
2. **Approval** at the right level:
   - Safe: senior researcher (automatic).
   - Euclid: the Site Director (the player, one tap).
   - Keter: the Site Director, plus an O5 decision that comes back hours
     later and may be no.
   - Anything the article forbids (049 surgery, biological 914 tests,
     physical contact with 106) is O5 only, and costs reputation even when
     granted.
3. **Staffing check.** The object's own rule must be met before the test can
   start:
   - three people for 173;
   - a guard at 914;
   - sedation and two armed guards for 049 and 939;
   - no guards inside the room for 035.
4. **The test** runs on camera (as now).
5. **Log.** It earns research points, and its integrity cost follows the
   object's class.

Exposure in a test makes the staff involved Class E (section 1).

---

## 5. A day at the site **[Game]**, following the documents' rhythms

| Time | What happens |
|---|---|
| 06:00 | Shift change. Posts are manned (914 x2, 035 x2, checkpoints). Upkeep jobs due today are listed. |
| 07:00-12:00 | Upkeep window: 173 cleaning crew, 939 cell rotation, 049 feeding, 035 case swap (on the days each is due). |
| 08:00-18:00 | Tests run as approved. |
| 12:00 | O5 decisions on Keter requests come back. |
| All day | Patrols. 106 corrosion reports. 079 isolation check. |
| 18:00 | D-Class head count (a missing one is an alert). |
| 22:00 | Night shift: half the guards, no tests, lights down except in the 106 area. |
| End of day | Report, as now, plus an **incident report** for every breach, death or exposure. The O5 read them: three bad reports in a week brings a review (and a reputation loss). |

---

## 6. Alarms and breaches

Alert levels **[Game]**, borrowing the Foundation's habit of numbered
protocols:

| Level | Trigger | What the site does by itself |
|---|---|---|
| **Green** | Normal | Routine. |
| **Yellow** | Riot, Chaos at a gate, a Safe or Euclid object loose, or an exposure | Checkpoints lock behind the incident. Response team to the room. Tests in that zone stop. |
| **Orange** | A Keter loose, 939's monitors flat, 008 contamination, or power lost | Zone lockdown. The site PA announces it. Non-essential staff go to their rooms. MTF Epsilon-11 deploy "when standard protocols fail" **[Wiki]**. |
| **Red** | Two or more Keters loose, a gate lost, or 8 hours of no contact with 008 on site | Full lockdown. Beta-7 for biology, Nu-7 "Hammer Down" for loss of contact **[Wiki]**. The warheads become available to the Director (Gate B, two keys) **[CB]**. |

Task forces the site can call:
- **Epsilon-11 "Nine-Tailed Fox"**: internal security. The site's usual call
  (as now: two squads a day). **[Wiki]**
- **Beta-7 "Maz Hatters"**: biological, chemical and radiological hazards,
  and cleanup. This is the call for an 008 breach. **[Wiki]**
- **Nu-7 "Hammer Down"**: battalion strength, sent when contact with a major
  facility is lost. They arrive in force, late and expensively: the
  last-chance call. **[Wiki]**
- **Alpha-45 "Janitors"**: repair after a breach. They restore integrity to
  damaged cells faster than containment staff can. **[Wiki]**

Chaos Insurgency raids stay as they are.

---

## 7. What this means for each game

### Site Director (DSi, PC; 3DS director build)
- An **approval queue** on the TESTS tab, with O5 answers coming back later.
- **Upkeep jobs from section 3**, each with the crew it needs, in place of
  generic upkeep.
- **Containment specialists** as a new hire.
- **Alert levels**, with the site acting on its own.
- Beta-7, Nu-7 and Alpha-45 as further calls.
- The 106 **Recall Protocol** as a multi-step order, in place of the one-tap
  FEMUR.
- Incident reports and the O5 review.

### Black Circuit 3D (security officer)
The documents make the guard's job specific, so the shift gets goals
(milestone 2) straight from them:
- **Posts**: stand watch at 914 or outside 035 when assigned.
- **Escorts**: walk D-Class to tests and back. You lead them; they follow.
- **173 cleaning crew**: be one of the three, keep eyes on it while the
  janitor works, blink when the other watcher is looking.
- **Keycards**: your card is Level 3, so the Director's office and the
  warheads stay shut.
- **Radio requests** (X), by situation:
  - backup;
  - MTF on a loose SCP (as now);
  - **the Recall Protocol when 106 is loose**: Containment brings a D-Class
    to the 106 chamber under escort, or you escort one yourself. The PA
    announces it, and 106 is drawn there;
  - medical for Class E;
  - an incineration request in 008 rooms, once you have cleared them.
- **Alert level** on the HUD, with PA announcements (the SCP:CB announcer
  lines fit here).
- **Incident report** at the end of a shift: what you did, who died, and
  what was recontained.

---

## 8. Order of work

Each step is playable on its own:

1. **Recall Protocol for 106** in both games. **Done.**
   - The core runs it in stages (`bc_state.recall`): a D-Class lure is
     escorted to the chamber, goes on the PA every 20 minutes (two ticks)
     until 106 comes, and the chamber seals with 106 inside. The lure dies;
     the chamber needs an hour to reset.
   - Director: LURE in SCP-106's chamber, or in the room 106 is in.
   - 3D game: X while 106 is loose asks for it. You hear the lure on the PA
     and the magnets as the chamber seals.
   - Tests: 30 of 30 core runs recontain it (about 25 ticks, mostly the
     escort's walk). In the 3D game it took 163 s.
   - Not yet: escorting the lure yourself as the guard.
2. **Alert levels and the PA** in both games. **Done.**
   - The core keeps a site alert (`bc_state.alert`, with its zone and
     reason). It rises at once and falls after half an hour (three ticks)
     of calm:
     - **Yellow**: CI, infected or rioting D-Class anywhere, or a Safe or
       Euclid object loose. The PA announces it.
     - **Orange**: a Keter object or SCP-008 loose, contamination, or a power
       failure. The checkpoints on that zone's side seal, idle researchers go
       to their quarters, and the MTF are ordered after every loose object
       they can reach. Tests in that zone are held until it lifts.
     - **Red**: two Keters, or three objects, loose at once. Both checkpoints
       seal and every test is held.
   - A lockdown seal is not a Director's lock: researchers, guards, MTF and
     CI pass it with their cards (unless SCP-079 is loose); D-Class and the
     anomalies do not. It lifts by itself once the alert falls below orange.
   - Director: the header shows the level (red blinks), the ALERT tab gives
     it with its reason, and a checkpoint's details say "LOCKDOWN (cards)".
   - 3D game: a coloured chip by the clock, the PA chime on every change
     (SCP:CB's PA sound), an alarm at orange and the siren at red. Sealed
     checkpoint doors slam shut; A opens one with your card.
   - Not yet: warheads at red. (Beta-7 came with step 7, Nu-7 with step 8,
     the 8-hour 008 rule with step 7.) 939's monitors came with step 3's cell rotation.
3. **Per-object upkeep jobs** in both games. **Done.**
   - Each object has one job on its documents' schedule (`BC_SCP[].upkeep`,
     `bc_scp.due`): 173 cleaning, 049 carcass delivery, 939 cell rotation,
     008 seal inspection and 035 glass case every 2 days; 079 isolation check
     daily; 914 every 5 days; 106 chamber review every 6 days (the documents
     say 13; the campaign is 30 days) and after any breach. SCP-012 has none.
   - Due and late jobs head the task board each morning. A late job costs
     integrity every day on top of the wear: Safe 5, Euclid 10, Keter 18. A
     job that is called off or cancelled goes back on the board.
   - **Containment specialists**: a new hire ($80K, pay 10 a day, three on
     staff at the start) in hazmat suits. Jobs for 049, 106, 939, 008 and 035
     need them; SCP-008 contamination doesn't take them.
   - The rules that bite: 173's cleaning (three D-Class, a guard covering
     them; was one D-Class and two guards until step 5) is aborted when
     anyone is lost, and with fewer than three left in the cell 173 kills
     someone and gets out half the time;
     a botched 939 rotation takes a specialist ("pulse monitors flat") and the
     breach declares itself.
   - With no Director (the 3D game), Containment books the jobs due that day,
     from 08:00. The HUD shows a job under way in your room.
   - Fixed on the way: SCP-079's checkpoint seals now lift when it is
     rebooted. Before, they stayed until the Director unlocked them, which
     could leave Heavy Containment cut off from the Entrance Zone.
   - Tests: 143 of 200 bot-run campaigns won (162 before: the upkeep load is
     real), the idle Director still loses all 200.
   - Not yet: the 3D guard joining a crew as a watcher, 914's standing guard
     pair, 035's "guards may not enter" and the 3-hour exposure cap.
4. **Test approvals** by class, and the O5 answers. **Done** (Site Director).
   - `bc_test_approval()`: upkeep jobs and Safe objects' tests sign
     themselves off; Euclid tests are the Director's (booking is the
     approval); Keter tests need the O5 Council; forbidden tests
     (`bc_test_info.forbidden`: 049's cure procedure, 914 Very Fine with a
     live subject, the 106 pocket-dimension probe) are O5 only.
   - ASK O5 (`BC_O_REQUEST`) files a request. The Council sits at 12:00 and
     18:00 and each of its 13 members votes. A Keter test needs 7 votes, a
     forbidden one 9 (the 106 article's two-thirds), and a forbidden grant
     costs 5 reputation. Members lean on the site's reputation: a Keter test
     passes 36% of the time at reputation 30 and 95% at 80; a forbidden one
     4% and 28%.
   - The board shows O5, O5 ONLY, the sitting a request waits for, or the
     result (OK 9-4, NO 5-8). A test that is booked and never runs goes back
     on the board, approval kept.
   - Staffing rules are now in the test data and checked by the tests: three
     people in 173's cell with a guard, a guard at every 914 test, two
     armed guards at 049 and 939 tests, and a specialist to sedate 939.
   - Tests: 135 of 200 bot campaigns won (the bot files Keter requests in
     the morning and skips forbidden ones).
   - The 3D game has no Director filing requests, so nothing changes there.
   - Not yet: approval costs for D-Class in 914, a log of past requests, and
     Class E for staff exposed in a test (step 6).
5. **Keycards and clearance** (in 3D, door levels; in the director game,
   who can be sent where). **Done.**
   - `bc_room_level()`: offices and the D-Class cells 1; labs, test rooms,
     servers, electrical, storage, Safe and Euclid cells 2; Keter chambers,
     the 008 lab and the armories 3; the Director's office and the warheads
     4. Halls, checkpoints, gates, cafeteria and Medical Bay are open.
   - Cards (`bc_clearance()`): researchers and specialists 2, guards 3, MTF
     teams 4 (a commander's card), D-Class none. The 939 staff's Level 4 and
     the 008 file's Level 4 are left out: every 939 crew would need MTF.
   - The Director's office moved off the Entrance Zone corridor (it swapped
     places with Electrical) so that a Level 4 door doesn't cut the zone in
     two. Both Level 4 rooms are dead ends now.
   - Director game: SEND only to rooms the card opens (`bc_may_post()`; the
     button says "need L3"); D-Class go where a guard takes them. A test
     crew goes in on its senior card (`bc_test_card()` >= `bc_test_level()`
     for every test, checked by the tests), so the 106 chamber review and the
     008 seal inspection take a guard, and every 914 test has a Level 3
     (its article). Doors govern postings, not walking through, and alarms
     open every door to the response. A CI mole only goes for a cell its card
     opens (researchers can't reach the Keter chambers); CI raids stop a tick
     to blow a Level 3 chamber door. The STAFF tab shows each card and the
     room panel each door's level.
   - 3D game: the player carries the role's card (`BC_ROLE[].card`; the guard
     is Level 3). A door's level is the room on its far side, leaving needs no
     card, and someone with a high enough card in the room badges you
     through. Level 4 doors say "LEVEL 4 CARD REQUIRED" and show orange on
     the pause map.
   - With it, from playtesting: 173's cleaning crew became three D-Class and
     one guard covering them.
   - Tests: 129 of 200 bot campaigns won (the cleaning crew uses more
     D-Class), the idle Director still loses all 200.
   - Not yet: cards found on bodies, stolen cards, and the O5's Level 5.
6. **Class E, quarantine and psych checks** (012, 035, exposures). **Done.**
   - `bc_unit.classE` (the SCP + 1) and `bc_test_info.exposes`. The exposing
     tests are 012 exposure observation, 035 host compatibility, 939
     amnestic exhalation, 008 exposure trial, the 106 probe and 914 Very Fine
     organic. Staff in the room when one finishes, even after a breach, are
     Class E. So is anyone in a room with SCP-035's host (its article:
     immediate psychological evaluation), and anyone in SCP-012's cell when
     the power fails (light reached the score). D-Class are not classed.
   - Class E staff can't be sent, posted, recalled or put on a crew. When free,
     they walk to the Medical Bay, where `BC_MEDBAY_BEDS` (4) screen them at a
     time: 6 ticks, or 12 with a psychological evaluation after 012 or 035
     (`bc_screen_ticks`). The evaluation fails 15% of the time after 012 and
     25% after 035 (`bc_psych_fail`): amnestics and a transfer, so the
     person leaves the site. It isn't a death and costs no reputation.
   - Director game: ALERT lists "Class E xN: quarantine at Medical", the
     Medical Bay panel shows the beds and who is waiting, a room shows its
     Class E, STAFF shows the count, and the day report counts exposures and
     transfers.
   - 3D game: the player can be exposed too. The task line says "CLASS E:
     REPORT TO THE MEDICAL BAY" and then counts down the screening. The
     player always passes.
   - Exposures don't raise the alert level (the table above says yellow).
     Each exposing test would put the site on yellow and stop tests in its
     zone.
   - Tests: 127 of 200 bot campaigns won; a bot campaign sees a few
     exposures, mostly from 012.
   - Not yet: 008 exposures (step 7), 035's three-hour cap and its
     psychologist, and 035's "guards may not enter".
7. **008 by the documents**: the slower infection clock, incineration,
   Beta-7. **Done.**
   - Infection is a clock (`bc_unit.infected`): symptoms at `BC_008_SYMPTOMS`
     (18 ticks, the article's three hours) and turning at `BC_008_TURN` (36
     ticks, six hours; the article's ~23 is too slow for a day of play).
     Breathing contamination (20% a tick, as before) or an instance's bite
     (half of its killing blows) now infects; nobody turns on the spot. MTF,
     containment specialists and CI are protected.
   - Infected staff are Class E (008). Medical's screening finds the
     infection and holds them in isolation (`BC_ISOLATED`, no bed used),
     where they die at the turn: there is no SCP-500 on site. Infected D-Class
     are not screened and turn where they stand; the ALERT tab counts down
     to it. In the 3D game the player gets "INFECTED (SCP-008): N min" and
     dies at the turn.
   - DECON is incineration ("BURN", $35): the room is clean, and everyone in
     it dies, staff included. The button shows "kills N".
   - A breach contaminates the lab and one room beyond it, and the lab's
     incinerators fire two ticks later if the power is on (they fail without
     it). Power out for eight hours (`BC_008_BLACKOUT`) burns the lab too.
   - MTF Beta-7 "Maz Hatters" ($150, once a day, while there is an outbreak):
     four hazmat MTF reach Gate B in three ticks, go for the nearest instance
     or contaminated room, clean a room in three ticks without burning it,
     and leave through Gate B when the site is clean. Their cards open alert
     lockdowns. With no Director (the 3D game) the site calls them itself.
   - With it, from playtesting: every cell shows its SCP while contained, on
     CCTV and in the 3D game (new models for 106's vessel, the 008 sample,
     079's computer, 012's score and 035's mask), and armed staff walking
     somewhere stop for a fight they walk into, so rioters can no longer slip
     past a guard on its way elsewhere.
   - Tests: 124 of 200 bot campaigns won (the bot burns only empty rooms and
     calls Beta-7 when people are inside), the idle Director still loses all
     200.
   - Not yet: the four months' quarantine for anyone leaving, Level 4 to read
     the file, and a site-wide warhead.
8. **More task forces** (Nu-7, Alpha-45) and **incident reports** with the
   O5 review. **Done.**
   - One `bc_unit.force` field for the called-in task forces (`BC_FORCE_*`),
     one call of each a day. They take no orders, draw no pay, run
     themselves (`forces()`), and leave through their gate when their job is
     done.
   - **Nu-7 "Hammer Down"**: $500, only at RED alert, eight MTF at Gate A an
     hour after the call, and reputation -2 (the O5 note that the site needed
     them). They go for the nearest hostiles or loose SCP and hold it like
     Epsilon-11 do. With no Director (the 3D game) the site calls them at red.
   - **Alpha-45 "Janitors"**: $180, from the orders of a cell under 60%
     integrity (not at orange or red), three specialists at Gate A 20 minutes
     later. They work cell by cell, weakest first, adding 2% a tick each, and
     leave once every cell is at 90%.
   - **Incident reports** (`bc_report`): one for every breach (closed at
     recontainment), riot and CI raid (closed when the last rioter or agent
     is gone), exposure, and staff death outside those. Deaths go on the
     newest open report. A report is bad if two or more staff died, it ran
     over three hours, it was still open at the end of the day, a D-Class
     got off the site, or an SCP was lost. One staff death alone is a
     loss, not a failure, except outside any incident.
   - **O5 review**: three bad reports in a week (the quota week) cost 4
     reputation, and the count starts again. A week with no bad report earns
     a commendation (+3).
   - Director: NU-7 in every room's orders at red, ALPHA45 in a failing
     cell's, both on the ALERT tab. The end of the day shows the reports on
     the top screen and the count and the week's bad ones on the report.
   - 3D game: the death screen lists the shift's incident reports.
   - Tests: about half of the bot's campaigns are won (97 of 200; 306 of 600
     on other seeds), down from 124 of 200: the bot's reports go bad about
     once a day, mostly guards killed fighting CI.
   - Not yet: warheads, and reports in the 3D game while alive.

## Sources

- SCP-173, 049, 106, 939, 008, 914, 079, 012, 035 (scp-wiki.wikidot.com/scp-NNN)
- Security Clearance Levels; Object Classes; Task Forces; Secure Facilities
  Locations (scp-wiki.wikidot.com)

All CC BY-SA 3.0. The articles change; check them again before relying on a
detail.
