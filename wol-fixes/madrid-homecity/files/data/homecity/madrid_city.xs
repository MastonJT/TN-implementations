// The streets of Madrid: the trams on their rails, the black brougham, the lacquered one and the hansom to unlock, and the people who let them pass.
// Written by a tool; do not edit the numbers by hand. Every vehicle stands at the middle of the city and its clips carry it along
// the streets, so that it goes round the bends instead of straight from point to point. The clips follow one timetable of
// 300 seconds, which repeats: no vehicle meets another. This script starts each clip when its time comes.
//   what, lasts: the clips of the timetable, vehicle after vehicle, and their seconds (0: until the next round); begins: the second of the round each one begins; firstOf: a vehicle's
//   first clip when the city opens; loopOf: the first one of its round; tickOf: when its first round begins, in seconds.
//   The clock of the scripts stands still in a home city, and showing or hiding a unit empties its queue, so the time is kept by
//   units that nobody sees and that only wait: one for the clips of each vehicle and one for its rounds. A round begins while the
//   vehicle is out of sight, so that what is lost from clip to clip never adds up.
//   nose, tail: where the vehicle is at each second of the round, for the walkers. y of the nose: -1 when it is not on the streets, else
//   0 to 3 (once the side with room; no longer used). y of the tail: how far the coupling between the car and its horses is from
//   the straight line tail - nose, to its left (+) or right (-): the tram stands at the palace with its horses already in the bend.
//   longOf: from the tail to the coupling.
extern const int cWaits = 13;                 // what hcUnitGetActionType says of a unit that waits
int gTicker = -1;                             // waits a quarter of a second, again and again
bool gTicking = false;
float gNow = 0.0;                             // the second of the round: put right whenever a clip starts
float gAge = 0.0;                             // seconds since the city opened, for the walkers
bool gModern = false;
bool gCab = false;                            // the hansom and the lacquered brougham: unlocked by the player
bool gLacquered = false;
int gWires = -1;                              // the electric tram's poles and wires: seen only with it
int gHere = -1;                               // the middle of the city, where a vehicle's clips begin, and a place far behind the houses
int gAway = -1;
int gLook = 0;                                // the vehicle to look at now
float begins_0(int i = 0)
{
   if (i == 13) return(0.00);
   if (i == 14) return(1.85);
   if (i == 15) return(14.45);
   if (i == 16) return(70.15);
   if (i == 17) return(111.05);
   if (i == 18) return(165.70);
   if (i == 19) return(170.30);
   return(0.0);
}
float begins_1(int i = 0)
{
   if (i == 20) return(195.05);
   if (i == 21) return(204.60);
   if (i == 22) return(241.40);
   if (i == 23) return(253.30);
   if (i == 24) return(1.85);
   if (i == 25) return(14.45);
   if (i == 26) return(70.15);
   if (i == 39) return(0.00);
   return(0.0);
}
float begins_2(int i = 0)
{
   if (i == 40) return(1.00);
   if (i == 41) return(28.20);
   if (i == 42) return(56.55);
   if (i == 43) return(113.65);
   if (i == 44) return(141.30);
   if (i == 45) return(162.40);
   if (i == 46) return(170.95);
   if (i == 47) return(254.15);
   if (i == 48) return(261.55);
   if (i == 49) return(293.45);
   if (i == 50) return(1.00);
   if (i == 51) return(28.20);
   if (i == 52) return(0.00);
   if (i == 53) return(2.95);
   if (i == 54) return(37.05);
   if (i == 55) return(68.75);
   if (i == 56) return(78.30);
   if (i == 57) return(108.15);
   if (i == 58) return(248.30);
   if (i == 59) return(2.95);
   return(0.0);
}
float begins_3(int i = 0)
{
   if (i == 60) return(37.05);
   if (i == 61) return(68.75);
   if (i == 62) return(78.30);
   if (i == 63) return(108.15);
   if (i == 64) return(0.00);
   if (i == 65) return(30.90);
   if (i == 66) return(39.50);
   if (i == 67) return(97.50);
   if (i == 68) return(116.80);
   if (i == 69) return(134.15);
   if (i == 70) return(142.75);
   if (i == 71) return(180.90);
   if (i == 72) return(189.50);
   if (i == 73) return(247.50);
   if (i == 74) return(266.80);
   if (i == 75) return(284.15);
   if (i == 76) return(292.75);
   if (i == 77) return(30.90);
   if (i == 78) return(39.50);
   if (i == 79) return(97.50);
   return(0.0);
}
float begins_4(int i = 0)
{
   if (i == 80) return(116.80);
   if (i == 81) return(134.15);
   if (i == 82) return(142.75);
   if (i == 83) return(180.90);
   if (i == 84) return(189.50);
   if (i == 85) return(247.50);
   return(0.0);
}
float begins(int i = 0)
{
   if (i < 20) return(begins_0(i));
   if (i < 40) return(begins_1(i));
   if (i < 60) return(begins_2(i));
   if (i < 80) return(begins_3(i));
   if (i < 100) return(begins_4(i));
   return(0.0);
}
float lasts_0(int i = 0)
{
   if (i == 13) return(1.85);
   if (i == 14) return(12.60);
   if (i == 15) return(55.70);
   if (i == 16) return(0.00);
   if (i == 17) return(54.65);
   if (i == 18) return(4.60);
   if (i == 19) return(24.75);
   return(0.0);
}
float lasts_1(int i = 0)
{
   if (i == 20) return(9.55);
   if (i == 21) return(36.80);
   if (i == 22) return(11.90);
   if (i == 23) return(48.55);
   if (i == 24) return(12.60);
   if (i == 25) return(55.70);
   if (i == 26) return(0.00);
   if (i == 39) return(1.00);
   return(0.0);
}
float lasts_2(int i = 0)
{
   if (i == 40) return(27.20);
   if (i == 41) return(0.00);
   if (i == 42) return(57.10);
   if (i == 43) return(27.65);
   if (i == 44) return(21.10);
   if (i == 45) return(8.55);
   if (i == 46) return(83.20);
   if (i == 47) return(7.40);
   if (i == 48) return(31.90);
   if (i == 49) return(7.55);
   if (i == 50) return(27.20);
   if (i == 51) return(0.00);
   if (i == 52) return(2.95);
   if (i == 53) return(34.10);
   if (i == 54) return(31.70);
   if (i == 55) return(9.55);
   if (i == 56) return(29.85);
   if (i == 57) return(0.00);
   if (i == 58) return(54.65);
   if (i == 59) return(34.10);
   return(0.0);
}
float lasts_3(int i = 0)
{
   if (i == 60) return(31.70);
   if (i == 61) return(9.55);
   if (i == 62) return(29.85);
   if (i == 63) return(0.00);
   if (i == 64) return(30.90);
   if (i == 65) return(8.60);
   if (i == 66) return(58.00);
   if (i == 67) return(19.30);
   if (i == 68) return(17.35);
   if (i == 69) return(8.60);
   if (i == 70) return(38.15);
   if (i == 71) return(8.60);
   if (i == 72) return(58.00);
   if (i == 73) return(0.00);
   if (i == 74) return(17.35);
   if (i == 75) return(8.60);
   if (i == 76) return(38.15);
   if (i == 77) return(8.60);
   if (i == 78) return(58.00);
   if (i == 79) return(19.30);
   return(0.0);
}
float lasts_4(int i = 0)
{
   if (i == 80) return(17.35);
   if (i == 81) return(8.60);
   if (i == 82) return(38.15);
   if (i == 83) return(8.60);
   if (i == 84) return(58.00);
   if (i == 85) return(0.00);
   return(0.0);
}
float lasts(int i = 0)
{
   if (i < 20) return(lasts_0(i));
   if (i < 40) return(lasts_1(i));
   if (i < 60) return(lasts_2(i));
   if (i < 80) return(lasts_3(i));
   if (i < 100) return(lasts_4(i));
   return(0.0);
}
string what_0(int i = 0)
{
   if (i == 13) return("Go6");
   if (i == 14) return("Stand3");
   if (i == 15) return("Go4");
   if (i == 16) return("Stand4");
   if (i == 17) return("Go5");
   if (i == 18) return("Stand5");
   if (i == 19) return("Go1");
   return("");
}
string what_1(int i = 0)
{
   if (i == 20) return("Stand1");
   if (i == 21) return("Go2");
   if (i == 22) return("Stand2");
   if (i == 23) return("Go3");
   if (i == 24) return("Stand3");
   if (i == 25) return("Go4");
   if (i == 26) return("Stand4");
   if (i == 39) return("Stand3");
   return("");
}
string what_2(int i = 0)
{
   if (i == 40) return("Go4");
   if (i == 41) return("Stand4");
   if (i == 42) return("Go5");
   if (i == 43) return("Stand5");
   if (i == 44) return("Go1");
   if (i == 45) return("Stand1");
   if (i == 46) return("Go2");
   if (i == 47) return("Stand2");
   if (i == 48) return("Go3");
   if (i == 49) return("Stand3");
   if (i == 50) return("Go4");
   if (i == 51) return("Stand4");
   if (i == 52) return("Go4");
   if (i == 53) return("Stand1");
   if (i == 54) return("Go2");
   if (i == 55) return("Stand2");
   if (i == 56) return("Go3");
   if (i == 57) return("Stand3");
   if (i == 58) return("Go1");
   if (i == 59) return("Stand1");
   return("");
}
string what_3(int i = 0)
{
   if (i == 60) return("Go2");
   if (i == 61) return("Stand2");
   if (i == 62) return("Go3");
   if (i == 63) return("Stand3");
   if (i == 64) return("Go4");
   if (i == 65) return("Stand2");
   if (i == 66) return("Go3");
   if (i == 67) return("Stand3");
   if (i == 68) return("Go1");
   if (i == 69) return("Stand1");
   if (i == 70) return("Go2");
   if (i == 71) return("Stand2");
   if (i == 72) return("Go3");
   if (i == 73) return("Stand3");
   if (i == 74) return("Go1");
   if (i == 75) return("Stand1");
   if (i == 76) return("Go2");
   if (i == 77) return("Stand2");
   if (i == 78) return("Go3");
   if (i == 79) return("Stand3");
   return("");
}
string what_4(int i = 0)
{
   if (i == 80) return("Go1");
   if (i == 81) return("Stand1");
   if (i == 82) return("Go2");
   if (i == 83) return("Stand2");
   if (i == 84) return("Go3");
   if (i == 85) return("Stand3");
   return("");
}
string what(int i = 0)
{
   if (i < 20) return(what_0(i));
   if (i < 40) return(what_1(i));
   if (i < 60) return(what_2(i));
   if (i < 80) return(what_3(i));
   if (i < 100) return(what_4(i));
   return("");
}
int firstOf(int i = 0)
{
   if (i == 1) return(13);
   if (i == 3) return(39);
   if (i == 4) return(52);
   if (i == 5) return(64);
   return(0);
}
int loopOf(int i = 0)
{
   if (i == 1) return(17);
   if (i == 3) return(42);
   if (i == 4) return(58);
   if (i == 5) return(74);
   return(0);
}
float tickOf(int i = 0)
{
   if (i == 1) return(111.05);
   if (i == 3) return(56.55);
   if (i == 4) return(248.30);
   if (i == 5) return(266.80);
   return(0.0);
}
int vehicleOf(int i = 0)
{
   if (i == 1) return(1);
   if (i == 3) return(3);
   if (i == 4) return(4);
   if (i == 5) return(5);
   if (i == 6) return(5);
   return(-1);
}
int gUnit1 = -1;
int gUnit3 = -1;
int gUnit4 = -1;
int gUnit5 = -1;
int gUnit6 = -1;
int getUnit(int i = 0)
{
   if (i == 1) return(gUnit1);
   if (i == 3) return(gUnit3);
   if (i == 4) return(gUnit4);
   if (i == 5) return(gUnit5);
   if (i == 6) return(gUnit6);
   return(-1);
}
void setUnit(int i = 0, int v = -1)
{
   if (i == 1) gUnit1 = v;
   if (i == 3) gUnit3 = v;
   if (i == 4) gUnit4 = v;
   if (i == 5) gUnit5 = v;
   if (i == 6) gUnit6 = v;
}
int gKeeper1 = -1;
int gKeeper3 = -1;
int gKeeper4 = -1;
int gKeeper5 = -1;
int getKeeper(int i = 0)
{
   if (i == 1) return(gKeeper1);
   if (i == 3) return(gKeeper3);
   if (i == 4) return(gKeeper4);
   if (i == 5) return(gKeeper5);
   return(-1);
}
void setKeeper(int i = 0, int v = -1)
{
   if (i == 1) gKeeper1 = v;
   if (i == 3) gKeeper3 = v;
   if (i == 4) gKeeper4 = v;
   if (i == 5) gKeeper5 = v;
}
int gRound1 = -1;
int gRound3 = -1;
int gRound4 = -1;
int gRound5 = -1;
int getRound(int i = 0)
{
   if (i == 1) return(gRound1);
   if (i == 3) return(gRound3);
   if (i == 4) return(gRound4);
   if (i == 5) return(gRound5);
   return(-1);
}
void setRound(int i = 0, int v = -1)
{
   if (i == 1) gRound1 = v;
   if (i == 3) gRound3 = v;
   if (i == 4) gRound4 = v;
   if (i == 5) gRound5 = v;
}
int gStep1 = 13;
int gStep3 = 39;
int gStep4 = 52;
int gStep5 = 64;
int getStep(int i = 0)
{
   if (i == 1) return(gStep1);
   if (i == 3) return(gStep3);
   if (i == 4) return(gStep4);
   if (i == 5) return(gStep5);
   return(0);
}
void setStep(int i = 0, int v = 0)
{
   if (i == 1) gStep1 = v;
   if (i == 3) gStep3 = v;
   if (i == 4) gStep4 = v;
   if (i == 5) gStep5 = v;
}
int gBusy1 = 0;
int gBusy3 = 0;
int gBusy4 = 0;
int gBusy5 = 0;
int getBusy(int i = 0)
{
   if (i == 1) return(gBusy1);
   if (i == 3) return(gBusy3);
   if (i == 4) return(gBusy4);
   if (i == 5) return(gBusy5);
   return(0);
}
void setBusy(int i = 0, int v = 0)
{
   if (i == 1) gBusy1 = v;
   if (i == 3) gBusy3 = v;
   if (i == 4) gBusy4 = v;
   if (i == 5) gBusy5 = v;
}
int gTurning1 = 0;
int gTurning3 = 0;
int gTurning4 = 0;
int gTurning5 = 0;
int getTurning(int i = 0)
{
   if (i == 1) return(gTurning1);
   if (i == 3) return(gTurning3);
   if (i == 4) return(gTurning4);
   if (i == 5) return(gTurning5);
   return(0);
}
void setTurning(int i = 0, int v = 0)
{
   if (i == 1) gTurning1 = v;
   if (i == 3) gTurning3 = v;
   if (i == 4) gTurning4 = v;
   if (i == 5) gTurning5 = v;
}
bool runs(int v = 0)                          // 0 and 2 were the red and the green brougham, which other cities have
{
   return((v != 0) && (v != 2));
}
float roomOf(int i = 0)
{
   if (i == 1) return(0.92);
   if (i == 3) return(0.92);
   if (i == 4) return(0.92);
   if (i == 5) return(1.23);
   return(1.0);
}
float longOf(int i = 0)
{
   if (i == 1) return(2.65);
   if (i == 3) return(2.65);
   if (i == 4) return(0.86);
   if (i == 5) return(6.24);
   return(1.0);
}
string walkers(int i = 0)
{
   if (i == 0) return("citizen");
   if (i == 1) return("citizenbusy");
   if (i == 2) return("sweeper");
   if (i == 3) return("drunk");
   if (i == 4) return("shipmentUnit");
   return("");
}
float gAside0 = 0.0;
float gAside1 = 0.0;
float gAside2 = 0.0;
float gAside3 = 0.0;
float gAside4 = 0.0;
float gAside5 = 0.0;
float gAside6 = 0.0;
float gAside7 = 0.0;
float gAside8 = 0.0;
float gAside9 = 0.0;
float gAside10 = 0.0;
float gAside11 = 0.0;
float gAside12 = 0.0;
float gAside13 = 0.0;
float gAside14 = 0.0;
float gAside15 = 0.0;
float gAside16 = 0.0;
float gAside17 = 0.0;
float gAside18 = 0.0;
float gAside19 = 0.0;
float gAside20 = 0.0;
float gAside21 = 0.0;
float gAside22 = 0.0;
float gAside23 = 0.0;
float gAside24 = 0.0;
float gAside25 = 0.0;
float gAside26 = 0.0;
float gAside27 = 0.0;
float gAside28 = 0.0;
float gAside29 = 0.0;
float gAside30 = 0.0;
float gAside31 = 0.0;
float gAside32 = 0.0;
float gAside33 = 0.0;
float gAside34 = 0.0;
float gAside35 = 0.0;
float gAside36 = 0.0;
float gAside37 = 0.0;
float gAside38 = 0.0;
float gAside39 = 0.0;
float gAside40 = 0.0;
float gAside41 = 0.0;
float gAside42 = 0.0;
float gAside43 = 0.0;
float gAside44 = 0.0;
float gAside45 = 0.0;
float gAside46 = 0.0;
float gAside47 = 0.0;
float gAside48 = 0.0;
float gAside49 = 0.0;
float gAside50 = 0.0;
float gAside51 = 0.0;
float gAside52 = 0.0;
float gAside53 = 0.0;
float gAside54 = 0.0;
float gAside55 = 0.0;
float gAside56 = 0.0;
float gAside57 = 0.0;
float gAside58 = 0.0;
float gAside59 = 0.0;
float gAside60 = 0.0;
float gAside61 = 0.0;
float gAside62 = 0.0;
float gAside63 = 0.0;
float gAside64 = 0.0;
float gAside65 = 0.0;
float gAside66 = 0.0;
float gAside67 = 0.0;
float gAside68 = 0.0;
float gAside69 = 0.0;
float gAside70 = 0.0;
float gAside71 = 0.0;
float gAside72 = 0.0;
float gAside73 = 0.0;
float gAside74 = 0.0;
float gAside75 = 0.0;
float gAside76 = 0.0;
float gAside77 = 0.0;
float gAside78 = 0.0;
float gAside79 = 0.0;
float getAside(int i = 0)
{
   if (i == 0) return(gAside0);
   if (i == 1) return(gAside1);
   if (i == 2) return(gAside2);
   if (i == 3) return(gAside3);
   if (i == 4) return(gAside4);
   if (i == 5) return(gAside5);
   if (i == 6) return(gAside6);
   if (i == 7) return(gAside7);
   if (i == 8) return(gAside8);
   if (i == 9) return(gAside9);
   if (i == 10) return(gAside10);
   if (i == 11) return(gAside11);
   if (i == 12) return(gAside12);
   if (i == 13) return(gAside13);
   if (i == 14) return(gAside14);
   if (i == 15) return(gAside15);
   if (i == 16) return(gAside16);
   if (i == 17) return(gAside17);
   if (i == 18) return(gAside18);
   if (i == 19) return(gAside19);
   if (i == 20) return(gAside20);
   if (i == 21) return(gAside21);
   if (i == 22) return(gAside22);
   if (i == 23) return(gAside23);
   if (i == 24) return(gAside24);
   if (i == 25) return(gAside25);
   if (i == 26) return(gAside26);
   if (i == 27) return(gAside27);
   if (i == 28) return(gAside28);
   if (i == 29) return(gAside29);
   if (i == 30) return(gAside30);
   if (i == 31) return(gAside31);
   if (i == 32) return(gAside32);
   if (i == 33) return(gAside33);
   if (i == 34) return(gAside34);
   if (i == 35) return(gAside35);
   if (i == 36) return(gAside36);
   if (i == 37) return(gAside37);
   if (i == 38) return(gAside38);
   if (i == 39) return(gAside39);
   if (i == 40) return(gAside40);
   if (i == 41) return(gAside41);
   if (i == 42) return(gAside42);
   if (i == 43) return(gAside43);
   if (i == 44) return(gAside44);
   if (i == 45) return(gAside45);
   if (i == 46) return(gAside46);
   if (i == 47) return(gAside47);
   if (i == 48) return(gAside48);
   if (i == 49) return(gAside49);
   if (i == 50) return(gAside50);
   if (i == 51) return(gAside51);
   if (i == 52) return(gAside52);
   if (i == 53) return(gAside53);
   if (i == 54) return(gAside54);
   if (i == 55) return(gAside55);
   if (i == 56) return(gAside56);
   if (i == 57) return(gAside57);
   if (i == 58) return(gAside58);
   if (i == 59) return(gAside59);
   if (i == 60) return(gAside60);
   if (i == 61) return(gAside61);
   if (i == 62) return(gAside62);
   if (i == 63) return(gAside63);
   if (i == 64) return(gAside64);
   if (i == 65) return(gAside65);
   if (i == 66) return(gAside66);
   if (i == 67) return(gAside67);
   if (i == 68) return(gAside68);
   if (i == 69) return(gAside69);
   if (i == 70) return(gAside70);
   if (i == 71) return(gAside71);
   if (i == 72) return(gAside72);
   if (i == 73) return(gAside73);
   if (i == 74) return(gAside74);
   if (i == 75) return(gAside75);
   if (i == 76) return(gAside76);
   if (i == 77) return(gAside77);
   if (i == 78) return(gAside78);
   if (i == 79) return(gAside79);
   return(100000000.0);
}
void setAside(int i = 0, float v = 100000000.0)
{
   if (i == 0) gAside0 = v;
   if (i == 1) gAside1 = v;
   if (i == 2) gAside2 = v;
   if (i == 3) gAside3 = v;
   if (i == 4) gAside4 = v;
   if (i == 5) gAside5 = v;
   if (i == 6) gAside6 = v;
   if (i == 7) gAside7 = v;
   if (i == 8) gAside8 = v;
   if (i == 9) gAside9 = v;
   if (i == 10) gAside10 = v;
   if (i == 11) gAside11 = v;
   if (i == 12) gAside12 = v;
   if (i == 13) gAside13 = v;
   if (i == 14) gAside14 = v;
   if (i == 15) gAside15 = v;
   if (i == 16) gAside16 = v;
   if (i == 17) gAside17 = v;
   if (i == 18) gAside18 = v;
   if (i == 19) gAside19 = v;
   if (i == 20) gAside20 = v;
   if (i == 21) gAside21 = v;
   if (i == 22) gAside22 = v;
   if (i == 23) gAside23 = v;
   if (i == 24) gAside24 = v;
   if (i == 25) gAside25 = v;
   if (i == 26) gAside26 = v;
   if (i == 27) gAside27 = v;
   if (i == 28) gAside28 = v;
   if (i == 29) gAside29 = v;
   if (i == 30) gAside30 = v;
   if (i == 31) gAside31 = v;
   if (i == 32) gAside32 = v;
   if (i == 33) gAside33 = v;
   if (i == 34) gAside34 = v;
   if (i == 35) gAside35 = v;
   if (i == 36) gAside36 = v;
   if (i == 37) gAside37 = v;
   if (i == 38) gAside38 = v;
   if (i == 39) gAside39 = v;
   if (i == 40) gAside40 = v;
   if (i == 41) gAside41 = v;
   if (i == 42) gAside42 = v;
   if (i == 43) gAside43 = v;
   if (i == 44) gAside44 = v;
   if (i == 45) gAside45 = v;
   if (i == 46) gAside46 = v;
   if (i == 47) gAside47 = v;
   if (i == 48) gAside48 = v;
   if (i == 49) gAside49 = v;
   if (i == 50) gAside50 = v;
   if (i == 51) gAside51 = v;
   if (i == 52) gAside52 = v;
   if (i == 53) gAside53 = v;
   if (i == 54) gAside54 = v;
   if (i == 55) gAside55 = v;
   if (i == 56) gAside56 = v;
   if (i == 57) gAside57 = v;
   if (i == 58) gAside58 = v;
   if (i == 59) gAside59 = v;
   if (i == 60) gAside60 = v;
   if (i == 61) gAside61 = v;
   if (i == 62) gAside62 = v;
   if (i == 63) gAside63 = v;
   if (i == 64) gAside64 = v;
   if (i == 65) gAside65 = v;
   if (i == 66) gAside66 = v;
   if (i == 67) gAside67 = v;
   if (i == 68) gAside68 = v;
   if (i == 69) gAside69 = v;
   if (i == 70) gAside70 = v;
   if (i == 71) gAside71 = v;
   if (i == 72) gAside72 = v;
   if (i == 73) gAside73 = v;
   if (i == 74) gAside74 = v;
   if (i == 75) gAside75 = v;
   if (i == 76) gAside76 = v;
   if (i == 77) gAside77 = v;
   if (i == 78) gAside78 = v;
   if (i == 79) gAside79 = v;
}
int gPusher0 = -1;
int gPusher1 = -1;
int gPusher2 = -1;
int gPusher3 = -1;
int gPusher4 = -1;
int gPusher5 = -1;
int gPusher6 = -1;
int gPusher7 = -1;
int gPusher8 = -1;
int gPusher9 = -1;
int gPusher10 = -1;
int gPusher11 = -1;
int gPusher12 = -1;
int gPusher13 = -1;
int gPusher14 = -1;
int gPusher15 = -1;
int gPusher16 = -1;
int gPusher17 = -1;
int gPusher18 = -1;
int gPusher19 = -1;
int gPusher20 = -1;
int gPusher21 = -1;
int gPusher22 = -1;
int gPusher23 = -1;
int gPusher24 = -1;
int gPusher25 = -1;
int gPusher26 = -1;
int gPusher27 = -1;
int gPusher28 = -1;
int gPusher29 = -1;
int gPusher30 = -1;
int gPusher31 = -1;
int gPusher32 = -1;
int gPusher33 = -1;
int gPusher34 = -1;
int gPusher35 = -1;
int gPusher36 = -1;
int gPusher37 = -1;
int gPusher38 = -1;
int gPusher39 = -1;
int gPusher40 = -1;
int gPusher41 = -1;
int gPusher42 = -1;
int gPusher43 = -1;
int gPusher44 = -1;
int gPusher45 = -1;
int gPusher46 = -1;
int gPusher47 = -1;
int gPusher48 = -1;
int gPusher49 = -1;
int gPusher50 = -1;
int gPusher51 = -1;
int gPusher52 = -1;
int gPusher53 = -1;
int gPusher54 = -1;
int gPusher55 = -1;
int gPusher56 = -1;
int gPusher57 = -1;
int gPusher58 = -1;
int gPusher59 = -1;
int gPusher60 = -1;
int gPusher61 = -1;
int gPusher62 = -1;
int gPusher63 = -1;
int gPusher64 = -1;
int gPusher65 = -1;
int gPusher66 = -1;
int gPusher67 = -1;
int gPusher68 = -1;
int gPusher69 = -1;
int gPusher70 = -1;
int gPusher71 = -1;
int gPusher72 = -1;
int gPusher73 = -1;
int gPusher74 = -1;
int gPusher75 = -1;
int gPusher76 = -1;
int gPusher77 = -1;
int gPusher78 = -1;
int gPusher79 = -1;
int getPusher(int i = 0)
{
   if (i == 0) return(gPusher0);
   if (i == 1) return(gPusher1);
   if (i == 2) return(gPusher2);
   if (i == 3) return(gPusher3);
   if (i == 4) return(gPusher4);
   if (i == 5) return(gPusher5);
   if (i == 6) return(gPusher6);
   if (i == 7) return(gPusher7);
   if (i == 8) return(gPusher8);
   if (i == 9) return(gPusher9);
   if (i == 10) return(gPusher10);
   if (i == 11) return(gPusher11);
   if (i == 12) return(gPusher12);
   if (i == 13) return(gPusher13);
   if (i == 14) return(gPusher14);
   if (i == 15) return(gPusher15);
   if (i == 16) return(gPusher16);
   if (i == 17) return(gPusher17);
   if (i == 18) return(gPusher18);
   if (i == 19) return(gPusher19);
   if (i == 20) return(gPusher20);
   if (i == 21) return(gPusher21);
   if (i == 22) return(gPusher22);
   if (i == 23) return(gPusher23);
   if (i == 24) return(gPusher24);
   if (i == 25) return(gPusher25);
   if (i == 26) return(gPusher26);
   if (i == 27) return(gPusher27);
   if (i == 28) return(gPusher28);
   if (i == 29) return(gPusher29);
   if (i == 30) return(gPusher30);
   if (i == 31) return(gPusher31);
   if (i == 32) return(gPusher32);
   if (i == 33) return(gPusher33);
   if (i == 34) return(gPusher34);
   if (i == 35) return(gPusher35);
   if (i == 36) return(gPusher36);
   if (i == 37) return(gPusher37);
   if (i == 38) return(gPusher38);
   if (i == 39) return(gPusher39);
   if (i == 40) return(gPusher40);
   if (i == 41) return(gPusher41);
   if (i == 42) return(gPusher42);
   if (i == 43) return(gPusher43);
   if (i == 44) return(gPusher44);
   if (i == 45) return(gPusher45);
   if (i == 46) return(gPusher46);
   if (i == 47) return(gPusher47);
   if (i == 48) return(gPusher48);
   if (i == 49) return(gPusher49);
   if (i == 50) return(gPusher50);
   if (i == 51) return(gPusher51);
   if (i == 52) return(gPusher52);
   if (i == 53) return(gPusher53);
   if (i == 54) return(gPusher54);
   if (i == 55) return(gPusher55);
   if (i == 56) return(gPusher56);
   if (i == 57) return(gPusher57);
   if (i == 58) return(gPusher58);
   if (i == 59) return(gPusher59);
   if (i == 60) return(gPusher60);
   if (i == 61) return(gPusher61);
   if (i == 62) return(gPusher62);
   if (i == 63) return(gPusher63);
   if (i == 64) return(gPusher64);
   if (i == 65) return(gPusher65);
   if (i == 66) return(gPusher66);
   if (i == 67) return(gPusher67);
   if (i == 68) return(gPusher68);
   if (i == 69) return(gPusher69);
   if (i == 70) return(gPusher70);
   if (i == 71) return(gPusher71);
   if (i == 72) return(gPusher72);
   if (i == 73) return(gPusher73);
   if (i == 74) return(gPusher74);
   if (i == 75) return(gPusher75);
   if (i == 76) return(gPusher76);
   if (i == 77) return(gPusher77);
   if (i == 78) return(gPusher78);
   if (i == 79) return(gPusher79);
   return(-1);
}
void setPusher(int i = 0, int v = -1)
{
   if (i == 0) gPusher0 = v;
   if (i == 1) gPusher1 = v;
   if (i == 2) gPusher2 = v;
   if (i == 3) gPusher3 = v;
   if (i == 4) gPusher4 = v;
   if (i == 5) gPusher5 = v;
   if (i == 6) gPusher6 = v;
   if (i == 7) gPusher7 = v;
   if (i == 8) gPusher8 = v;
   if (i == 9) gPusher9 = v;
   if (i == 10) gPusher10 = v;
   if (i == 11) gPusher11 = v;
   if (i == 12) gPusher12 = v;
   if (i == 13) gPusher13 = v;
   if (i == 14) gPusher14 = v;
   if (i == 15) gPusher15 = v;
   if (i == 16) gPusher16 = v;
   if (i == 17) gPusher17 = v;
   if (i == 18) gPusher18 = v;
   if (i == 19) gPusher19 = v;
   if (i == 20) gPusher20 = v;
   if (i == 21) gPusher21 = v;
   if (i == 22) gPusher22 = v;
   if (i == 23) gPusher23 = v;
   if (i == 24) gPusher24 = v;
   if (i == 25) gPusher25 = v;
   if (i == 26) gPusher26 = v;
   if (i == 27) gPusher27 = v;
   if (i == 28) gPusher28 = v;
   if (i == 29) gPusher29 = v;
   if (i == 30) gPusher30 = v;
   if (i == 31) gPusher31 = v;
   if (i == 32) gPusher32 = v;
   if (i == 33) gPusher33 = v;
   if (i == 34) gPusher34 = v;
   if (i == 35) gPusher35 = v;
   if (i == 36) gPusher36 = v;
   if (i == 37) gPusher37 = v;
   if (i == 38) gPusher38 = v;
   if (i == 39) gPusher39 = v;
   if (i == 40) gPusher40 = v;
   if (i == 41) gPusher41 = v;
   if (i == 42) gPusher42 = v;
   if (i == 43) gPusher43 = v;
   if (i == 44) gPusher44 = v;
   if (i == 45) gPusher45 = v;
   if (i == 46) gPusher46 = v;
   if (i == 47) gPusher47 = v;
   if (i == 48) gPusher48 = v;
   if (i == 49) gPusher49 = v;
   if (i == 50) gPusher50 = v;
   if (i == 51) gPusher51 = v;
   if (i == 52) gPusher52 = v;
   if (i == 53) gPusher53 = v;
   if (i == 54) gPusher54 = v;
   if (i == 55) gPusher55 = v;
   if (i == 56) gPusher56 = v;
   if (i == 57) gPusher57 = v;
   if (i == 58) gPusher58 = v;
   if (i == 59) gPusher59 = v;
   if (i == 60) gPusher60 = v;
   if (i == 61) gPusher61 = v;
   if (i == 62) gPusher62 = v;
   if (i == 63) gPusher63 = v;
   if (i == 64) gPusher64 = v;
   if (i == 65) gPusher65 = v;
   if (i == 66) gPusher66 = v;
   if (i == 67) gPusher67 = v;
   if (i == 68) gPusher68 = v;
   if (i == 69) gPusher69 = v;
   if (i == 70) gPusher70 = v;
   if (i == 71) gPusher71 = v;
   if (i == 72) gPusher72 = v;
   if (i == 73) gPusher73 = v;
   if (i == 74) gPusher74 = v;
   if (i == 75) gPusher75 = v;
   if (i == 76) gPusher76 = v;
   if (i == 77) gPusher77 = v;
   if (i == 78) gPusher78 = v;
   if (i == 79) gPusher79 = v;
}
vector nose_1_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(-8.47, 0, -4.61));
   if (k == 1) return(xsVectorSet(-9.11, 0, -4.62));
   if (k == 2) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 3) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 4) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 5) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 6) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 7) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 8) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 9) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 10) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 11) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 12) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 13) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 14) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 15) return(xsVectorSet(-9.25, 0, -4.62));
   if (k == 16) return(xsVectorSet(-9.68, 0, -4.64));
   if (k == 17) return(xsVectorSet(-11.02, 0, -4.76));
   if (k == 18) return(xsVectorSet(-13.22, 0, -5.59));
   if (k == 19) return(xsVectorSet(-13.85, 0, -8.44));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_1(int k = 0)
{
   if (k == 20) return(xsVectorSet(-11.59, 0, -10.85));
   if (k == 21) return(xsVectorSet(-8.95, 0, -12.44));
   if (k == 22) return(xsVectorSet(-6.31, 0, -13.90));
   if (k == 23) return(xsVectorSet(-3.72, 0, -15.41));
   if (k == 24) return(xsVectorSet(-1.21, 0, -17.06));
   if (k == 25) return(xsVectorSet(1.22, 0, -18.81));
   if (k == 26) return(xsVectorSet(3.63, 0, -20.59));
   if (k == 27) return(xsVectorSet(6.10, 0, -22.31));
   if (k == 28) return(xsVectorSet(8.73, 0, -23.75));
   if (k == 29) return(xsVectorSet(11.59, 0, -24.66));
   if (k == 30) return(xsVectorSet(14.60, 0, -24.78));
   if (k == 31) return(xsVectorSet(17.54, 0, -24.07));
   if (k == 32) return(xsVectorSet(20.22, 0, -22.69));
   if (k == 33) return(xsVectorSet(22.67, 0, -20.93));
   if (k == 34) return(xsVectorSet(25.09, 1, -19.15));
   if (k == 35) return(xsVectorSet(27.78, 0, -17.84));
   if (k == 36) return(xsVectorSet(30.79, 0, -17.61));
   if (k == 37) return(xsVectorSet(33.73, 0, -18.34));
   if (k == 38) return(xsVectorSet(36.42, 0, -19.74));
   if (k == 39) return(xsVectorSet(38.90, 0, -21.43));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_2(int k = 0)
{
   if (k == 40) return(xsVectorSet(41.39, 0, -23.11));
   if (k == 41) return(xsVectorSet(44.08, 0, -24.43));
   if (k == 42) return(xsVectorSet(47.04, 0, -24.97));
   if (k == 43) return(xsVectorSet(50.04, 0, -24.57));
   if (k == 44) return(xsVectorSet(52.87, 0, -23.51));
   if (k == 45) return(xsVectorSet(55.57, 0, -22.19));
   if (k == 46) return(xsVectorSet(58.35, 0, -21.07));
   if (k == 47) return(xsVectorSet(61.35, 0, -21.11));
   if (k == 48) return(xsVectorSet(64.03, 0, -22.59));
   if (k == 49) return(xsVectorSet(66.41, 0, -24.44));
   if (k == 50) return(xsVectorSet(68.81, 0, -26.25));
   if (k == 51) return(xsVectorSet(71.40, 0, -27.77));
   if (k == 52) return(xsVectorSet(74.18, 0, -28.89));
   if (k == 53) return(xsVectorSet(77.11, 0, -29.59));
   if (k == 54) return(xsVectorSet(80.09, 0, -29.94));
   if (k == 55) return(xsVectorSet(83.09, 1, -30.02));
   if (k == 56) return(xsVectorSet(86.09, 1, -29.98));
   if (k == 57) return(xsVectorSet(89.09, 0, -29.93));
   if (k == 58) return(xsVectorSet(92.09, 0, -29.92));
   if (k == 59) return(xsVectorSet(95.09, 0, -29.94));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(98.09, 0, -29.93));
   if (k == 61) return(xsVectorSet(101.09, 0, -29.85));
   if (k == 62) return(xsVectorSet(104.09, 0, -29.94));
   if (k == 63) return(xsVectorSet(107.05, 0, -30.42));
   if (k == 64) return(xsVectorSet(110.02, 3, -30.89));
   if (k == 65) return(xsVectorSet(113.00, 3, -31.19));
   if (k == 66) return(xsVectorSet(116.00, 3, -31.33));
   if (k == 67) return(xsVectorSet(119.00, 3, -31.38));
   if (k == 68) return(xsVectorSet(122.00, 3, -31.39));
   if (k == 69) return(xsVectorSet(125.00, 3, -31.39));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_5(int k = 0)
{
   if (k == 112) return(xsVectorSet(115.79, 3, -28.76));
   if (k == 113) return(xsVectorSet(112.79, 3, -28.67));
   if (k == 114) return(xsVectorSet(109.80, 3, -28.46));
   if (k == 115) return(xsVectorSet(106.80, 0, -28.29));
   if (k == 116) return(xsVectorSet(103.80, 0, -28.21));
   if (k == 117) return(xsVectorSet(100.80, 0, -28.21));
   if (k == 118) return(xsVectorSet(97.80, 0, -28.29));
   if (k == 119) return(xsVectorSet(94.80, 0, -28.33));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_6(int k = 0)
{
   if (k == 120) return(xsVectorSet(91.82, 0, -27.97));
   if (k == 121) return(xsVectorSet(88.90, 0, -27.28));
   if (k == 122) return(xsVectorSet(85.98, 0, -26.60));
   if (k == 123) return(xsVectorSet(83.03, 0, -26.03));
   if (k == 124) return(xsVectorSet(80.08, 0, -25.49));
   if (k == 125) return(xsVectorSet(77.21, 0, -24.63));
   if (k == 126) return(xsVectorSet(74.48, 0, -23.36));
   if (k == 127) return(xsVectorSet(71.78, 0, -22.06));
   if (k == 128) return(xsVectorSet(69.01, 0, -20.92));
   if (k == 129) return(xsVectorSet(66.14, 0, -20.02));
   if (k == 130) return(xsVectorSet(63.20, 0, -19.45));
   if (k == 131) return(xsVectorSet(60.20, 0, -19.21));
   if (k == 132) return(xsVectorSet(57.20, 0, -19.20));
   if (k == 133) return(xsVectorSet(54.20, 0, -19.24));
   if (k == 134) return(xsVectorSet(51.20, 0, -19.13));
   if (k == 135) return(xsVectorSet(48.22, 0, -18.75));
   if (k == 136) return(xsVectorSet(45.29, 0, -18.10));
   if (k == 137) return(xsVectorSet(42.41, 0, -17.29));
   if (k == 138) return(xsVectorSet(39.51, 0, -16.49));
   if (k == 139) return(xsVectorSet(36.57, 0, -15.89));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_7(int k = 0)
{
   if (k == 140) return(xsVectorSet(33.58, 0, -15.63));
   if (k == 141) return(xsVectorSet(30.58, 0, -15.82));
   if (k == 142) return(xsVectorSet(27.65, 0, -16.49));
   if (k == 143) return(xsVectorSet(24.86, 0, -17.61));
   if (k == 144) return(xsVectorSet(22.21, 0, -19.03));
   if (k == 145) return(xsVectorSet(19.66, 0, -20.60));
   if (k == 146) return(xsVectorSet(17.16, 0, -22.27));
   if (k == 147) return(xsVectorSet(14.75, 0, -24.06));
   if (k == 148) return(xsVectorSet(12.51, 0, -26.05));
   if (k == 149) return(xsVectorSet(10.53, 0, -28.31));
   if (k == 150) return(xsVectorSet(8.88, 0, -30.82));
   if (k == 151) return(xsVectorSet(7.53, 0, -33.51));
   if (k == 152) return(xsVectorSet(6.38, 0, -36.28));
   if (k == 153) return(xsVectorSet(5.33, 0, -39.09));
   if (k == 154) return(xsVectorSet(4.36, 1, -41.93));
   if (k == 155) return(xsVectorSet(3.56, 0, -44.82));
   if (k == 156) return(xsVectorSet(3.04, 0, -47.78));
   if (k == 157) return(xsVectorSet(2.82, 0, -50.78));
   if (k == 158) return(xsVectorSet(2.71, 0, -53.77));
   if (k == 159) return(xsVectorSet(2.36, 0, -56.75));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_8(int k = 0)
{
   if (k == 160) return(xsVectorSet(1.20, 0, -59.51));
   if (k == 161) return(xsVectorSet(-1.57, 0, -60.81));
   if (k == 162) return(xsVectorSet(-4.64, 0, -60.21));
   if (k == 163) return(xsVectorSet(-7.44, 0, -59.00));
   if (k == 164) return(xsVectorSet(-10.32, 0, -58.20));
   if (k == 165) return(xsVectorSet(-13.28, 0, -58.78));
   if (k == 171) return(xsVectorSet(-8.82, 0, -58.17));
   if (k == 172) return(xsVectorSet(-5.90, 0, -59.09));
   if (k == 173) return(xsVectorSet(-3.11, 0, -60.22));
   if (k == 174) return(xsVectorSet(-0.14, 0, -60.54));
   if (k == 175) return(xsVectorSet(2.55, 0, -59.14));
   if (k == 176) return(xsVectorSet(3.97, 0, -56.39));
   if (k == 177) return(xsVectorSet(4.31, 0, -53.34));
   if (k == 178) return(xsVectorSet(4.21, 1, -50.32));
   if (k == 179) return(xsVectorSet(4.38, 0, -47.33));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_9(int k = 0)
{
   if (k == 180) return(xsVectorSet(5.35, 0, -44.48));
   if (k == 181) return(xsVectorSet(6.77, 0, -41.83));
   if (k == 182) return(xsVectorSet(8.11, 0, -39.15));
   if (k == 183) return(xsVectorSet(9.20, 0, -36.35));
   if (k == 184) return(xsVectorSet(10.13, 0, -33.50));
   if (k == 185) return(xsVectorSet(11.09, 0, -30.65));
   if (k == 186) return(xsVectorSet(12.27, 0, -27.90));
   if (k == 187) return(xsVectorSet(13.86, 0, -25.35));
   if (k == 188) return(xsVectorSet(16.06, 0, -23.30));
   if (k == 189) return(xsVectorSet(18.70, 0, -21.83));
   if (k == 190) return(xsVectorSet(21.43, 0, -20.56));
   if (k == 191) return(xsVectorSet(24.16, 1, -19.35));
   if (k == 192) return(xsVectorSet(26.66, 0, -18.38));
   if (k == 193) return(xsVectorSet(28.46, 0, -17.92));
   if (k == 194) return(xsVectorSet(29.26, 0, -17.80));
   if (k == 195) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 196) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 197) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 198) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 199) return(xsVectorSet(29.42, 0, -17.79));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_10(int k = 0)
{
   if (k == 200) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 201) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 202) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 203) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 204) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 205) return(xsVectorSet(29.44, 0, -17.78));
   if (k == 206) return(xsVectorSet(29.76, 0, -17.76));
   if (k == 207) return(xsVectorSet(30.90, 0, -17.75));
   if (k == 208) return(xsVectorSet(33.08, 0, -18.11));
   if (k == 209) return(xsVectorSet(35.70, 0, -19.27));
   if (k == 210) return(xsVectorSet(38.23, 0, -20.93));
   if (k == 211) return(xsVectorSet(40.68, 0, -22.65));
   if (k == 212) return(xsVectorSet(43.30, 0, -24.12));
   if (k == 213) return(xsVectorSet(46.19, 0, -24.91));
   if (k == 214) return(xsVectorSet(49.21, 0, -24.76));
   if (k == 215) return(xsVectorSet(52.09, 0, -23.86));
   if (k == 216) return(xsVectorSet(54.82, 0, -22.57));
   if (k == 217) return(xsVectorSet(57.55, 0, -21.33));
   if (k == 218) return(xsVectorSet(60.51, 0, -20.91));
   if (k == 219) return(xsVectorSet(63.32, 0, -22.10));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_11(int k = 0)
{
   if (k == 220) return(xsVectorSet(65.75, 0, -23.92));
   if (k == 221) return(xsVectorSet(68.12, 0, -25.76));
   if (k == 222) return(xsVectorSet(70.65, 0, -27.38));
   if (k == 223) return(xsVectorSet(73.38, 0, -28.62));
   if (k == 224) return(xsVectorSet(76.28, 0, -29.43));
   if (k == 225) return(xsVectorSet(79.25, 1, -29.87));
   if (k == 226) return(xsVectorSet(82.25, 0, -30.02));
   if (k == 227) return(xsVectorSet(85.25, 0, -30.00));
   if (k == 228) return(xsVectorSet(88.25, 0, -29.94));
   if (k == 229) return(xsVectorSet(91.25, 0, -29.92));
   if (k == 230) return(xsVectorSet(94.25, 0, -29.93));
   if (k == 231) return(xsVectorSet(97.25, 0, -29.94));
   if (k == 232) return(xsVectorSet(100.25, 0, -29.87));
   if (k == 233) return(xsVectorSet(103.25, 1, -29.87));
   if (k == 234) return(xsVectorSet(106.22, 0, -30.27));
   if (k == 235) return(xsVectorSet(109.18, 3, -30.78));
   if (k == 236) return(xsVectorSet(112.16, 3, -31.12));
   if (k == 237) return(xsVectorSet(115.16, 3, -31.30));
   if (k == 238) return(xsVectorSet(118.16, 3, -31.37));
   if (k == 239) return(xsVectorSet(121.16, 3, -31.39));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_12(int k = 0)
{
   if (k == 240) return(xsVectorSet(124.16, 3, -31.39));
   if (k == 241) return(xsVectorSet(127.16, 3, -31.38));
   if (k == 254) return(xsVectorSet(116.54, 3, -28.75));
   if (k == 255) return(xsVectorSet(113.54, 3, -28.71));
   if (k == 256) return(xsVectorSet(110.55, 3, -28.51));
   if (k == 257) return(xsVectorSet(107.55, 0, -28.33));
   if (k == 258) return(xsVectorSet(104.55, 0, -28.22));
   if (k == 259) return(xsVectorSet(101.55, 0, -28.20));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_13(int k = 0)
{
   if (k == 260) return(xsVectorSet(98.55, 0, -28.27));
   if (k == 261) return(xsVectorSet(95.55, 0, -28.34));
   if (k == 262) return(xsVectorSet(92.56, 0, -28.11));
   if (k == 263) return(xsVectorSet(89.63, 0, -27.46));
   if (k == 264) return(xsVectorSet(86.71, 0, -26.76));
   if (k == 265) return(xsVectorSet(83.77, 0, -26.16));
   if (k == 266) return(xsVectorSet(80.82, 0, -25.63));
   if (k == 267) return(xsVectorSet(77.91, 0, -24.90));
   if (k == 268) return(xsVectorSet(75.16, 0, -23.70));
   if (k == 269) return(xsVectorSet(72.46, 0, -22.38));
   if (k == 270) return(xsVectorSet(69.71, 0, -21.18));
   if (k == 271) return(xsVectorSet(66.87, 0, -20.22));
   if (k == 272) return(xsVectorSet(63.94, 0, -19.56));
   if (k == 273) return(xsVectorSet(60.95, 0, -19.24));
   if (k == 274) return(xsVectorSet(57.95, 0, -19.19));
   if (k == 275) return(xsVectorSet(54.95, 0, -19.23));
   if (k == 276) return(xsVectorSet(51.95, 0, -19.17));
   if (k == 277) return(xsVectorSet(48.97, 0, -18.87));
   if (k == 278) return(xsVectorSet(46.02, 0, -18.29));
   if (k == 279) return(xsVectorSet(43.11, 0, -17.56));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(40.20, 0, -16.83));
   if (k == 281) return(xsVectorSet(37.25, 0, -16.25));
   if (k == 282) return(xsVectorSet(34.29, 0, -15.77));
   if (k == 283) return(xsVectorSet(31.36, 0, -15.13));
   if (k == 284) return(xsVectorSet(28.69, 0, -13.76));
   if (k == 285) return(xsVectorSet(26.71, 0, -11.46));
   if (k == 286) return(xsVectorSet(25.43, 0, -8.72));
   if (k == 287) return(xsVectorSet(24.33, 0, -5.92));
   if (k == 288) return(xsVectorSet(22.83, 0, -3.33));
   if (k == 289) return(xsVectorSet(20.51, 0, -1.41));
   if (k == 290) return(xsVectorSet(17.68, 0, -0.31));
   if (k == 291) return(xsVectorSet(14.94, 0, 0.89));
   if (k == 292) return(xsVectorSet(12.22, 0, 2.12));
   if (k == 293) return(xsVectorSet(9.20, 0, 2.14));
   if (k == 294) return(xsVectorSet(6.27, 0, 1.39));
   if (k == 295) return(xsVectorSet(3.52, 0, 0.16));
   if (k == 296) return(xsVectorSet(0.99, 0, -1.48));
   if (k == 297) return(xsVectorSet(-1.50, 0, -3.16));
   if (k == 298) return(xsVectorSet(-4.25, 0, -4.25));
   if (k == 299) return(xsVectorSet(-6.81, 0, -4.57));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1(int k = 0)
{
   if (k < 20) return(nose_1_0(k));
   if (k < 40) return(nose_1_1(k));
   if (k < 60) return(nose_1_2(k));
   if (k < 80) return(nose_1_3(k));
   if (k < 100) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 120) return(nose_1_5(k));
   if (k < 140) return(nose_1_6(k));
   if (k < 160) return(nose_1_7(k));
   if (k < 180) return(nose_1_8(k));
   if (k < 200) return(nose_1_9(k));
   if (k < 220) return(nose_1_10(k));
   if (k < 240) return(nose_1_11(k));
   if (k < 260) return(nose_1_12(k));
   if (k < 280) return(nose_1_13(k));
   if (k < 300) return(nose_1_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(31.40, 0, -15.72));
   if (k == 1) return(xsVectorSet(31.40, 0, -15.72));
   if (k == 2) return(xsVectorSet(31.26, 0, -15.74));
   if (k == 3) return(xsVectorSet(30.51, 0, -15.83));
   if (k == 4) return(xsVectorSet(28.74, 0, -16.18));
   if (k == 5) return(xsVectorSet(26.22, 0, -17.01));
   if (k == 6) return(xsVectorSet(23.52, 0, -18.29));
   if (k == 7) return(xsVectorSet(20.93, 0, -19.80));
   if (k == 8) return(xsVectorSet(18.40, 0, -21.43));
   if (k == 9) return(xsVectorSet(15.94, 0, -23.14));
   if (k == 10) return(xsVectorSet(13.60, 0, -25.02));
   if (k == 11) return(xsVectorSet(11.48, 0, -27.15));
   if (k == 12) return(xsVectorSet(9.66, 0, -29.54));
   if (k == 13) return(xsVectorSet(8.17, 0, -32.15));
   if (k == 14) return(xsVectorSet(6.94, 0, -34.89));
   if (k == 15) return(xsVectorSet(5.85, 0, -37.68));
   if (k == 16) return(xsVectorSet(4.83, 1, -40.51));
   if (k == 17) return(xsVectorSet(3.93, 1, -43.37));
   if (k == 18) return(xsVectorSet(3.26, 0, -46.29));
   if (k == 19) return(xsVectorSet(2.90, 0, -49.28));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_1(int k = 0)
{
   if (k == 20) return(xsVectorSet(2.77, 0, -52.28));
   if (k == 21) return(xsVectorSet(2.59, 0, -55.27));
   if (k == 22) return(xsVectorSet(1.94, 0, -58.20));
   if (k == 23) return(xsVectorSet(-0.02, 0, -60.45));
   if (k == 24) return(xsVectorSet(-3.15, 0, -60.66));
   if (k == 25) return(xsVectorSet(-6.06, 0, -59.62));
   if (k == 26) return(xsVectorSet(-8.85, 0, -58.49));
   if (k == 27) return(xsVectorSet(-11.83, 0, -58.28));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_2(int k = 0)
{
   if (k == 57) return(xsVectorSet(-9.58, 0, -58.13));
   if (k == 58) return(xsVectorSet(-6.60, 0, -58.79));
   if (k == 59) return(xsVectorSet(-3.82, 0, -59.97));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(-0.89, 0, -60.60));
   if (k == 61) return(xsVectorSet(1.97, 0, -59.67));
   if (k == 62) return(xsVectorSet(3.74, 0, -57.13));
   if (k == 63) return(xsVectorSet(4.29, 0, -54.10));
   if (k == 64) return(xsVectorSet(4.24, 1, -51.07));
   if (k == 65) return(xsVectorSet(4.27, 0, -48.07));
   if (k == 66) return(xsVectorSet(5.04, 0, -45.17));
   if (k == 67) return(xsVectorSet(6.41, 0, -42.49));
   if (k == 68) return(xsVectorSet(7.80, 0, -39.83));
   if (k == 69) return(xsVectorSet(8.95, 0, -37.06));
   if (k == 70) return(xsVectorSet(9.90, 0, -34.21));
   if (k == 71) return(xsVectorSet(10.83, 0, -31.36));
   if (k == 72) return(xsVectorSet(11.94, 0, -28.57));
   if (k == 73) return(xsVectorSet(13.42, 0, -25.96));
   if (k == 74) return(xsVectorSet(15.45, 0, -23.75));
   if (k == 75) return(xsVectorSet(18.03, 0, -22.17));
   if (k == 76) return(xsVectorSet(20.74, 0, -20.87));
   if (k == 77) return(xsVectorSet(23.48, 0, -19.64));
   if (k == 78) return(xsVectorSet(26.26, 0, -18.52));
   if (k == 79) return(xsVectorSet(29.18, 0, -17.81));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_4(int k = 0)
{
   if (k == 80) return(xsVectorSet(32.19, 0, -17.90));
   if (k == 81) return(xsVectorSet(35.04, 0, -18.91));
   if (k == 82) return(xsVectorSet(37.61, 0, -20.49));
   if (k == 83) return(xsVectorSet(40.06, 0, -22.23));
   if (k == 84) return(xsVectorSet(42.62, 0, -23.80));
   if (k == 85) return(xsVectorSet(45.45, 0, -24.80));
   if (k == 86) return(xsVectorSet(48.46, 0, -24.88));
   if (k == 87) return(xsVectorSet(51.39, 0, -24.13));
   if (k == 88) return(xsVectorSet(54.14, 0, -22.90));
   if (k == 89) return(xsVectorSet(56.85, 0, -21.60));
   if (k == 90) return(xsVectorSet(59.75, 0, -20.86));
   if (k == 91) return(xsVectorSet(62.66, 0, -21.70));
   if (k == 92) return(xsVectorSet(65.16, 0, -23.45));
   if (k == 93) return(xsVectorSet(67.52, 0, -25.31));
   if (k == 94) return(xsVectorSet(70.00, 0, -27.01));
   if (k == 95) return(xsVectorSet(72.68, 0, -28.35));
   if (k == 96) return(xsVectorSet(75.54, 0, -29.27));
   if (k == 97) return(xsVectorSet(78.50, 0, -29.79));
   if (k == 98) return(xsVectorSet(81.50, 0, -30.00));
   if (k == 99) return(xsVectorSet(84.50, 0, -30.01));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_5(int k = 0)
{
   if (k == 100) return(xsVectorSet(87.50, 0, -29.95));
   if (k == 101) return(xsVectorSet(90.50, 1, -29.92));
   if (k == 102) return(xsVectorSet(93.50, 0, -29.93));
   if (k == 103) return(xsVectorSet(96.50, 0, -29.94));
   if (k == 104) return(xsVectorSet(99.50, 0, -29.89));
   if (k == 105) return(xsVectorSet(102.50, 1, -29.84));
   if (k == 106) return(xsVectorSet(105.49, 0, -30.14));
   if (k == 107) return(xsVectorSet(108.44, 3, -30.66));
   if (k == 108) return(xsVectorSet(111.42, 3, -31.05));
   if (k == 109) return(xsVectorSet(114.41, 3, -31.27));
   if (k == 110) return(xsVectorSet(117.41, 3, -31.36));
   if (k == 111) return(xsVectorSet(120.41, 3, -31.39));
   if (k == 112) return(xsVectorSet(123.41, 3, -31.39));
   if (k == 113) return(xsVectorSet(126.41, 3, -31.39));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_7(int k = 0)
{
   if (k == 142) return(xsVectorSet(116.54, 3, -28.75));
   if (k == 143) return(xsVectorSet(113.54, 3, -28.71));
   if (k == 144) return(xsVectorSet(110.55, 3, -28.51));
   if (k == 145) return(xsVectorSet(107.55, 0, -28.33));
   if (k == 146) return(xsVectorSet(104.55, 0, -28.22));
   if (k == 147) return(xsVectorSet(101.55, 0, -28.20));
   if (k == 148) return(xsVectorSet(98.55, 0, -28.27));
   if (k == 149) return(xsVectorSet(95.55, 0, -28.34));
   if (k == 150) return(xsVectorSet(92.56, 0, -28.11));
   if (k == 151) return(xsVectorSet(89.63, 0, -27.46));
   if (k == 152) return(xsVectorSet(86.71, 0, -26.76));
   if (k == 153) return(xsVectorSet(83.77, 0, -26.16));
   if (k == 154) return(xsVectorSet(80.82, 0, -25.63));
   if (k == 155) return(xsVectorSet(77.91, 0, -24.90));
   if (k == 156) return(xsVectorSet(75.16, 0, -23.70));
   if (k == 157) return(xsVectorSet(72.46, 0, -22.38));
   if (k == 158) return(xsVectorSet(69.71, 0, -21.18));
   if (k == 159) return(xsVectorSet(67.02, 0, -20.26));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_8(int k = 0)
{
   if (k == 160) return(xsVectorSet(64.87, 0, -19.73));
   if (k == 161) return(xsVectorSet(63.74, 0, -19.53));
   if (k == 162) return(xsVectorSet(63.42, 0, -19.48));
   if (k == 163) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 164) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 165) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 166) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 167) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 168) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 169) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 170) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 171) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 172) return(xsVectorSet(63.24, 0, -19.45));
   if (k == 173) return(xsVectorSet(62.46, 0, -19.36));
   if (k == 174) return(xsVectorSet(60.61, 0, -19.23));
   if (k == 175) return(xsVectorSet(57.93, 0, -19.19));
   if (k == 176) return(xsVectorSet(54.95, 0, -19.23));
   if (k == 177) return(xsVectorSet(51.95, 0, -19.17));
   if (k == 178) return(xsVectorSet(48.97, 0, -18.87));
   if (k == 179) return(xsVectorSet(46.02, 0, -18.29));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_9(int k = 0)
{
   if (k == 180) return(xsVectorSet(43.11, 0, -17.56));
   if (k == 181) return(xsVectorSet(40.20, 0, -16.83));
   if (k == 182) return(xsVectorSet(37.25, 0, -16.25));
   if (k == 183) return(xsVectorSet(34.29, 0, -15.77));
   if (k == 184) return(xsVectorSet(31.36, 0, -15.13));
   if (k == 185) return(xsVectorSet(28.69, 0, -13.76));
   if (k == 186) return(xsVectorSet(26.71, 0, -11.46));
   if (k == 187) return(xsVectorSet(25.43, 0, -8.72));
   if (k == 188) return(xsVectorSet(24.33, 0, -5.92));
   if (k == 189) return(xsVectorSet(22.83, 0, -3.33));
   if (k == 190) return(xsVectorSet(20.51, 0, -1.41));
   if (k == 191) return(xsVectorSet(17.68, 0, -0.31));
   if (k == 192) return(xsVectorSet(14.94, 0, 0.89));
   if (k == 193) return(xsVectorSet(12.22, 0, 2.12));
   if (k == 194) return(xsVectorSet(9.20, 0, 2.14));
   if (k == 195) return(xsVectorSet(6.27, 0, 1.39));
   if (k == 196) return(xsVectorSet(3.52, 0, 0.16));
   if (k == 197) return(xsVectorSet(0.99, 0, -1.48));
   if (k == 198) return(xsVectorSet(-1.50, 0, -3.16));
   if (k == 199) return(xsVectorSet(-4.28, 0, -4.26));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_10(int k = 0)
{
   if (k == 200) return(xsVectorSet(-7.28, 0, -4.59));
   if (k == 201) return(xsVectorSet(-10.29, 0, -4.68));
   if (k == 202) return(xsVectorSet(-13.14, 0, -5.53));
   if (k == 203) return(xsVectorSet(-13.85, 0, -8.44));
   if (k == 204) return(xsVectorSet(-11.59, 0, -10.85));
   if (k == 205) return(xsVectorSet(-8.95, 0, -12.44));
   if (k == 206) return(xsVectorSet(-6.31, 0, -13.90));
   if (k == 207) return(xsVectorSet(-3.72, 0, -15.41));
   if (k == 208) return(xsVectorSet(-1.21, 0, -17.06));
   if (k == 209) return(xsVectorSet(1.22, 0, -18.81));
   if (k == 210) return(xsVectorSet(3.63, 0, -20.59));
   if (k == 211) return(xsVectorSet(6.10, 0, -22.31));
   if (k == 212) return(xsVectorSet(8.73, 0, -23.75));
   if (k == 213) return(xsVectorSet(11.59, 0, -24.66));
   if (k == 214) return(xsVectorSet(14.60, 0, -24.78));
   if (k == 215) return(xsVectorSet(17.54, 0, -24.07));
   if (k == 216) return(xsVectorSet(20.22, 0, -22.69));
   if (k == 217) return(xsVectorSet(22.67, 0, -20.93));
   if (k == 218) return(xsVectorSet(25.09, 1, -19.15));
   if (k == 219) return(xsVectorSet(27.78, 0, -17.84));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_11(int k = 0)
{
   if (k == 220) return(xsVectorSet(30.79, 0, -17.61));
   if (k == 221) return(xsVectorSet(33.73, 0, -18.34));
   if (k == 222) return(xsVectorSet(36.42, 0, -19.74));
   if (k == 223) return(xsVectorSet(38.90, 0, -21.43));
   if (k == 224) return(xsVectorSet(41.39, 0, -23.11));
   if (k == 225) return(xsVectorSet(44.08, 0, -24.43));
   if (k == 226) return(xsVectorSet(47.04, 0, -24.97));
   if (k == 227) return(xsVectorSet(50.04, 0, -24.57));
   if (k == 228) return(xsVectorSet(52.87, 0, -23.51));
   if (k == 229) return(xsVectorSet(55.57, 0, -22.19));
   if (k == 230) return(xsVectorSet(58.35, 0, -21.07));
   if (k == 231) return(xsVectorSet(61.35, 0, -21.11));
   if (k == 232) return(xsVectorSet(64.03, 0, -22.59));
   if (k == 233) return(xsVectorSet(66.41, 0, -24.44));
   if (k == 234) return(xsVectorSet(68.81, 0, -26.25));
   if (k == 235) return(xsVectorSet(71.40, 0, -27.77));
   if (k == 236) return(xsVectorSet(74.18, 0, -28.89));
   if (k == 237) return(xsVectorSet(77.11, 0, -29.59));
   if (k == 238) return(xsVectorSet(80.09, 0, -29.94));
   if (k == 239) return(xsVectorSet(83.09, 1, -30.02));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_12(int k = 0)
{
   if (k == 240) return(xsVectorSet(86.09, 1, -29.98));
   if (k == 241) return(xsVectorSet(89.09, 0, -29.93));
   if (k == 242) return(xsVectorSet(92.09, 0, -29.92));
   if (k == 243) return(xsVectorSet(95.09, 0, -29.94));
   if (k == 244) return(xsVectorSet(98.09, 0, -29.93));
   if (k == 245) return(xsVectorSet(101.09, 0, -29.85));
   if (k == 246) return(xsVectorSet(104.09, 0, -29.94));
   if (k == 247) return(xsVectorSet(107.05, 0, -30.42));
   if (k == 248) return(xsVectorSet(110.02, 3, -30.89));
   if (k == 249) return(xsVectorSet(113.00, 3, -31.19));
   if (k == 250) return(xsVectorSet(116.00, 3, -31.33));
   if (k == 251) return(xsVectorSet(119.00, 3, -31.38));
   if (k == 252) return(xsVectorSet(122.00, 3, -31.39));
   if (k == 253) return(xsVectorSet(125.00, 3, -31.39));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_13(int k = 0)
{
   if (k == 262) return(xsVectorSet(117.29, 3, -28.73));
   if (k == 263) return(xsVectorSet(114.29, 3, -28.75));
   if (k == 264) return(xsVectorSet(111.29, 3, -28.56));
   if (k == 265) return(xsVectorSet(108.30, 3, -28.37));
   if (k == 266) return(xsVectorSet(105.30, 0, -28.24));
   if (k == 267) return(xsVectorSet(102.30, 0, -28.20));
   if (k == 268) return(xsVectorSet(99.30, 0, -28.24));
   if (k == 269) return(xsVectorSet(96.30, 0, -28.33));
   if (k == 270) return(xsVectorSet(93.31, 0, -28.22));
   if (k == 271) return(xsVectorSet(90.36, 0, -27.64));
   if (k == 272) return(xsVectorSet(87.44, 0, -26.93));
   if (k == 273) return(xsVectorSet(84.51, 0, -26.30));
   if (k == 274) return(xsVectorSet(81.56, 0, -25.77));
   if (k == 275) return(xsVectorSet(78.63, 0, -25.13));
   if (k == 276) return(xsVectorSet(75.83, 0, -24.02));
   if (k == 277) return(xsVectorSet(73.14, 0, -22.70));
   if (k == 278) return(xsVectorSet(70.41, 0, -21.46));
   if (k == 279) return(xsVectorSet(67.59, 0, -20.43));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(64.68, 0, -19.69));
   if (k == 281) return(xsVectorSet(61.70, 0, -19.29));
   if (k == 282) return(xsVectorSet(58.70, 0, -19.19));
   if (k == 283) return(xsVectorSet(55.70, 0, -19.23));
   if (k == 284) return(xsVectorSet(52.70, 0, -19.21));
   if (k == 285) return(xsVectorSet(49.71, 0, -18.98));
   if (k == 286) return(xsVectorSet(46.75, 0, -18.46));
   if (k == 287) return(xsVectorSet(43.85, 0, -17.70));
   if (k == 288) return(xsVectorSet(40.96, 0, -16.87));
   if (k == 289) return(xsVectorSet(38.05, 0, -16.15));
   if (k == 290) return(xsVectorSet(35.22, 0, -15.72));
   if (k == 291) return(xsVectorSet(32.97, 0, -15.63));
   if (k == 292) return(xsVectorSet(31.77, 0, -15.69));
   if (k == 293) return(xsVectorSet(31.42, 0, -15.72));
   if (k == 294) return(xsVectorSet(31.40, 0, -15.72));
   if (k == 295) return(xsVectorSet(31.40, 0, -15.72));
   if (k == 296) return(xsVectorSet(31.40, 0, -15.72));
   if (k == 297) return(xsVectorSet(31.40, 0, -15.72));
   if (k == 298) return(xsVectorSet(31.40, 0, -15.72));
   if (k == 299) return(xsVectorSet(31.40, 0, -15.72));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3(int k = 0)
{
   if (k < 20) return(nose_3_0(k));
   if (k < 40) return(nose_3_1(k));
   if (k < 60) return(nose_3_2(k));
   if (k < 80) return(nose_3_3(k));
   if (k < 100) return(nose_3_4(k));
   if (k < 120) return(nose_3_5(k));
   if (k < 140) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 160) return(nose_3_7(k));
   if (k < 180) return(nose_3_8(k));
   if (k < 200) return(nose_3_9(k));
   if (k < 220) return(nose_3_10(k));
   if (k < 240) return(nose_3_11(k));
   if (k < 260) return(nose_3_12(k));
   if (k < 280) return(nose_3_13(k));
   if (k < 300) return(nose_3_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(-6.76, 0, -59.40));
   if (k == 1) return(xsVectorSet(-9.58, 0, -58.35));
   if (k == 2) return(xsVectorSet(-12.57, 0, -58.46));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_1(int k = 0)
{
   if (k == 38) return(xsVectorSet(-8.07, 0, -58.24));
   if (k == 39) return(xsVectorSet(-5.20, 0, -59.32));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_2(int k = 0)
{
   if (k == 40) return(xsVectorSet(-2.38, 0, -60.38));
   if (k == 41) return(xsVectorSet(0.61, 0, -60.40));
   if (k == 42) return(xsVectorSet(3.07, 0, -58.61));
   if (k == 43) return(xsVectorSet(4.22, 0, -55.70));
   if (k == 44) return(xsVectorSet(4.39, 1, -52.61));
   if (k == 45) return(xsVectorSet(4.25, 1, -49.58));
   if (k == 46) return(xsVectorSet(4.56, 0, -46.60));
   if (k == 47) return(xsVectorSet(5.66, 0, -43.80));
   if (k == 48) return(xsVectorSet(7.10, 0, -41.16));
   if (k == 49) return(xsVectorSet(8.40, 0, -38.45));
   if (k == 50) return(xsVectorSet(9.45, 0, -35.64));
   if (k == 51) return(xsVectorSet(10.37, 0, -32.78));
   if (k == 52) return(xsVectorSet(11.35, 0, -29.95));
   if (k == 53) return(xsVectorSet(12.61, 0, -27.23));
   if (k == 54) return(xsVectorSet(14.33, 0, -24.76));
   if (k == 55) return(xsVectorSet(16.67, 0, -22.86));
   if (k == 56) return(xsVectorSet(19.36, 0, -21.47));
   if (k == 57) return(xsVectorSet(22.10, 0, -20.23));
   if (k == 58) return(xsVectorSet(24.86, 1, -19.04));
   if (k == 59) return(xsVectorSet(27.69, 0, -18.06));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(30.68, 0, -17.71));
   if (k == 61) return(xsVectorSet(33.65, 0, -18.25));
   if (k == 62) return(xsVectorSet(36.37, 0, -19.61));
   if (k == 63) return(xsVectorSet(38.86, 0, -21.33));
   if (k == 64) return(xsVectorSet(41.32, 0, -23.04));
   if (k == 65) return(xsVectorSet(43.94, 0, -24.39));
   if (k == 66) return(xsVectorSet(46.37, 0, -24.96));
   if (k == 67) return(xsVectorSet(47.92, 0, -24.98));
   if (k == 68) return(xsVectorSet(48.48, 0, -24.93));
   if (k == 69) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 70) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 71) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 72) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 73) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 74) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 75) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 76) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 77) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 78) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 79) return(xsVectorSet(48.61, 0, -24.91));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_4(int k = 0)
{
   if (k == 80) return(xsVectorSet(49.12, 0, -24.83));
   if (k == 81) return(xsVectorSet(50.56, 0, -24.47));
   if (k == 82) return(xsVectorSet(52.86, 0, -23.57));
   if (k == 83) return(xsVectorSet(55.50, 0, -22.27));
   if (k == 84) return(xsVectorSet(58.27, 0, -21.10));
   if (k == 85) return(xsVectorSet(61.25, 0, -21.04));
   if (k == 86) return(xsVectorSet(63.97, 0, -22.46));
   if (k == 87) return(xsVectorSet(66.37, 0, -24.34));
   if (k == 88) return(xsVectorSet(68.75, 0, -26.17));
   if (k == 89) return(xsVectorSet(71.31, 0, -27.73));
   if (k == 90) return(xsVectorSet(74.09, 0, -28.87));
   if (k == 91) return(xsVectorSet(77.01, 0, -29.60));
   if (k == 92) return(xsVectorSet(79.99, 1, -29.96));
   if (k == 93) return(xsVectorSet(83.00, 1, -30.04));
   if (k == 94) return(xsVectorSet(86.00, 0, -30.00));
   if (k == 95) return(xsVectorSet(89.00, 0, -29.94));
   if (k == 96) return(xsVectorSet(92.00, 0, -29.93));
   if (k == 97) return(xsVectorSet(95.00, 0, -29.94));
   if (k == 98) return(xsVectorSet(98.00, 0, -29.93));
   if (k == 99) return(xsVectorSet(101.00, 0, -29.86));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_5(int k = 0)
{
   if (k == 100) return(xsVectorSet(104.00, 0, -29.92));
   if (k == 101) return(xsVectorSet(106.97, 0, -30.39));
   if (k == 102) return(xsVectorSet(109.93, 3, -30.87));
   if (k == 103) return(xsVectorSet(112.91, 3, -31.18));
   if (k == 104) return(xsVectorSet(115.91, 3, -31.33));
   if (k == 105) return(xsVectorSet(118.91, 3, -31.38));
   if (k == 106) return(xsVectorSet(121.91, 3, -31.39));
   if (k == 107) return(xsVectorSet(124.91, 3, -31.39));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_12(int k = 0)
{
   if (k == 249) return(xsVectorSet(116.54, 3, -28.75));
   if (k == 250) return(xsVectorSet(113.54, 3, -28.72));
   if (k == 251) return(xsVectorSet(110.55, 3, -28.52));
   if (k == 252) return(xsVectorSet(107.55, 0, -28.33));
   if (k == 253) return(xsVectorSet(104.55, 0, -28.22));
   if (k == 254) return(xsVectorSet(101.55, 0, -28.20));
   if (k == 255) return(xsVectorSet(98.55, 0, -28.26));
   if (k == 256) return(xsVectorSet(95.55, 0, -28.34));
   if (k == 257) return(xsVectorSet(92.56, 0, -28.12));
   if (k == 258) return(xsVectorSet(89.63, 0, -27.48));
   if (k == 259) return(xsVectorSet(86.71, 0, -26.77));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_13(int k = 0)
{
   if (k == 260) return(xsVectorSet(83.77, 0, -26.16));
   if (k == 261) return(xsVectorSet(80.82, 0, -25.63));
   if (k == 262) return(xsVectorSet(77.91, 0, -24.91));
   if (k == 263) return(xsVectorSet(75.15, 0, -23.72));
   if (k == 264) return(xsVectorSet(72.46, 0, -22.39));
   if (k == 265) return(xsVectorSet(69.71, 0, -21.19));
   if (k == 266) return(xsVectorSet(66.87, 0, -20.21));
   if (k == 267) return(xsVectorSet(63.94, 0, -19.54));
   if (k == 268) return(xsVectorSet(60.96, 0, -19.22));
   if (k == 269) return(xsVectorSet(57.95, 0, -19.18));
   if (k == 270) return(xsVectorSet(54.95, 0, -19.22));
   if (k == 271) return(xsVectorSet(51.95, 0, -19.18));
   if (k == 272) return(xsVectorSet(48.96, 0, -18.88));
   if (k == 273) return(xsVectorSet(46.02, 0, -18.30));
   if (k == 274) return(xsVectorSet(43.12, 0, -17.51));
   if (k == 275) return(xsVectorSet(40.24, 0, -16.68));
   if (k == 276) return(xsVectorSet(37.31, 0, -16.01));
   if (k == 277) return(xsVectorSet(34.34, 0, -15.65));
   if (k == 278) return(xsVectorSet(31.33, 0, -15.71));
   if (k == 279) return(xsVectorSet(28.37, 0, -16.25));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(25.54, 0, -17.26));
   if (k == 281) return(xsVectorSet(22.85, 0, -18.62));
   if (k == 282) return(xsVectorSet(20.28, 0, -20.18));
   if (k == 283) return(xsVectorSet(17.77, 0, -21.83));
   if (k == 284) return(xsVectorSet(15.33, 0, -23.58));
   if (k == 285) return(xsVectorSet(13.04, 0, -25.52));
   if (k == 286) return(xsVectorSet(10.98, 0, -27.71));
   if (k == 287) return(xsVectorSet(9.24, 0, -30.16));
   if (k == 288) return(xsVectorSet(7.82, 0, -32.81));
   if (k == 289) return(xsVectorSet(6.64, 0, -35.57));
   if (k == 290) return(xsVectorSet(5.57, 0, -38.38));
   if (k == 291) return(xsVectorSet(4.58, 1, -41.22));
   if (k == 292) return(xsVectorSet(3.73, 0, -44.09));
   if (k == 293) return(xsVectorSet(3.13, 0, -47.03));
   if (k == 294) return(xsVectorSet(2.84, 0, -50.02));
   if (k == 295) return(xsVectorSet(2.73, 0, -53.02));
   if (k == 296) return(xsVectorSet(2.49, 0, -56.01));
   if (k == 297) return(xsVectorSet(1.64, 0, -58.89));
   if (k == 298) return(xsVectorSet(-0.71, 0, -60.76));
   if (k == 299) return(xsVectorSet(-3.87, 0, -60.58));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4(int k = 0)
{
   if (k < 20) return(nose_4_0(k));
   if (k < 40) return(nose_4_1(k));
   if (k < 60) return(nose_4_2(k));
   if (k < 80) return(nose_4_3(k));
   if (k < 100) return(nose_4_4(k));
   if (k < 120) return(nose_4_5(k));
   if (k < 140) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 160) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 180) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 200) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 220) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 240) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 260) return(nose_4_12(k));
   if (k < 280) return(nose_4_13(k));
   if (k < 300) return(nose_4_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(58.72, 0, -20.31));
   if (k == 1) return(xsVectorSet(55.75, 0, -20.47));
   if (k == 2) return(xsVectorSet(52.81, 0, -21.04));
   if (k == 3) return(xsVectorSet(49.79, 0, -21.49));
   if (k == 4) return(xsVectorSet(46.78, 0, -21.49));
   if (k == 5) return(xsVectorSet(43.89, 0, -20.89));
   if (k == 6) return(xsVectorSet(41.12, 0, -19.79));
   if (k == 7) return(xsVectorSet(38.31, 0, -18.61));
   if (k == 8) return(xsVectorSet(35.49, 0, -17.52));
   if (k == 9) return(xsVectorSet(32.65, 0, -16.57));
   if (k == 10) return(xsVectorSet(29.80, 0, -15.62));
   if (k == 11) return(xsVectorSet(27.22, 0, -14.07));
   if (k == 12) return(xsVectorSet(25.24, 0, -11.93));
   if (k == 13) return(xsVectorSet(23.75, 0, -9.36));
   if (k == 14) return(xsVectorSet(22.75, 0, -6.53));
   if (k == 15) return(xsVectorSet(21.44, 0, -3.71));
   if (k == 16) return(xsVectorSet(19.36, 0, -1.57));
   if (k == 17) return(xsVectorSet(16.94, 0, 0.11));
   if (k == 18) return(xsVectorSet(14.16, 0, 1.20));
   if (k == 19) return(xsVectorSet(11.20, 0, 1.57));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_1(int k = 0)
{
   if (k == 20) return(xsVectorSet(8.24, 0, 1.20));
   if (k == 21) return(xsVectorSet(5.47, 0, 0.12));
   if (k == 22) return(xsVectorSet(2.79, 0, -1.31));
   if (k == 23) return(xsVectorSet(-0.03, 0, -2.53));
   if (k == 24) return(xsVectorSet(-2.89, 0, -3.44));
   if (k == 25) return(xsVectorSet(-5.62, 0, -2.63));
   if (k == 26) return(xsVectorSet(-8.29, 0, -1.31));
   if (k == 27) return(xsVectorSet(-11.32, 0, -0.21));
   if (k == 28) return(xsVectorSet(-13.73, 0, 0.76));
   if (k == 29) return(xsVectorSet(-15.31, 0, 1.42));
   if (k == 30) return(xsVectorSet(-15.94, 0, 1.65));
   if (k == 31) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 32) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 33) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 34) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 35) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 36) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 37) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 38) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 39) return(xsVectorSet(-16.05, 0, 1.69));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_2(int k = 0)
{
   if (k == 40) return(xsVectorSet(-16.08, 0, 1.70));
   if (k == 41) return(xsVectorSet(-16.47, 0, 1.81));
   if (k == 42) return(xsVectorSet(-17.78, 0, 1.91));
   if (k == 43) return(xsVectorSet(-19.66, 0, 0.63));
   if (k == 44) return(xsVectorSet(-20.19, 0, -1.49));
   if (k == 45) return(xsVectorSet(-18.96, 0, -4.04));
   if (k == 46) return(xsVectorSet(-16.03, 0, -5.55));
   if (k == 47) return(xsVectorSet(-12.65, 0, -7.11));
   if (k == 48) return(xsVectorSet(-9.95, 0, -8.48));
   if (k == 49) return(xsVectorSet(-7.23, 0, -9.74));
   if (k == 50) return(xsVectorSet(-4.47, 0, -10.93));
   if (k == 51) return(xsVectorSet(-2.06, 0, -12.71));
   if (k == 52) return(xsVectorSet(-0.32, 0, -15.05));
   if (k == 53) return(xsVectorSet(1.33, 0, -17.60));
   if (k == 54) return(xsVectorSet(3.46, 0, -19.84));
   if (k == 55) return(xsVectorSet(6.01, 0, -21.27));
   if (k == 56) return(xsVectorSet(8.83, 0, -22.21));
   if (k == 57) return(xsVectorSet(11.81, 0, -22.43));
   if (k == 58) return(xsVectorSet(14.74, 0, -21.90));
   if (k == 59) return(xsVectorSet(17.46, 0, -20.67));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(19.85, 0, -18.87));
   if (k == 61) return(xsVectorSet(22.34, 0, -17.06));
   if (k == 62) return(xsVectorSet(25.22, 0, -16.11));
   if (k == 63) return(xsVectorSet(28.13, 0, -15.86));
   if (k == 64) return(xsVectorSet(31.09, 0, -16.25));
   if (k == 65) return(xsVectorSet(33.98, 0, -17.12));
   if (k == 66) return(xsVectorSet(36.85, 0, -18.16));
   if (k == 67) return(xsVectorSet(39.64, 0, -19.31));
   if (k == 68) return(xsVectorSet(42.42, 0, -20.45));
   if (k == 69) return(xsVectorSet(45.30, 0, -21.31));
   if (k == 70) return(xsVectorSet(48.25, 0, -21.48));
   if (k == 71) return(xsVectorSet(51.20, 0, -21.13));
   if (k == 72) return(xsVectorSet(54.18, 0, -20.58));
   if (k == 73) return(xsVectorSet(57.21, 0, -20.22));
   if (k == 74) return(xsVectorSet(60.19, 0, -20.43));
   if (k == 75) return(xsVectorSet(63.04, 0, -21.19));
   if (k == 76) return(xsVectorSet(65.87, 0, -22.25));
   if (k == 77) return(xsVectorSet(68.64, 0, -23.46));
   if (k == 78) return(xsVectorSet(71.40, 0, -24.67));
   if (k == 79) return(xsVectorSet(74.20, 0, -25.76));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_4(int k = 0)
{
   if (k == 80) return(xsVectorSet(77.06, 0, -26.63));
   if (k == 81) return(xsVectorSet(79.99, 0, -27.25));
   if (k == 82) return(xsVectorSet(82.96, 0, -27.68));
   if (k == 83) return(xsVectorSet(85.95, 0, -27.97));
   if (k == 84) return(xsVectorSet(88.94, 0, -28.26));
   if (k == 85) return(xsVectorSet(91.92, 0, -28.62));
   if (k == 86) return(xsVectorSet(94.92, 0, -28.80));
   if (k == 87) return(xsVectorSet(97.91, 0, -28.87));
   if (k == 88) return(xsVectorSet(100.91, 0, -29.04));
   if (k == 89) return(xsVectorSet(103.91, 0, -29.13));
   if (k == 90) return(xsVectorSet(106.91, 0, -29.21));
   if (k == 91) return(xsVectorSet(109.91, 3, -29.30));
   if (k == 92) return(xsVectorSet(112.91, 3, -29.38));
   if (k == 93) return(xsVectorSet(115.91, 3, -29.43));
   if (k == 94) return(xsVectorSet(118.91, 3, -29.44));
   if (k == 95) return(xsVectorSet(121.91, 3, -29.46));
   if (k == 96) return(xsVectorSet(124.91, 3, -29.47));
   if (k == 97) return(xsVectorSet(127.91, 3, -29.47));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_5(int k = 0)
{
   if (k == 117) return(xsVectorSet(117.38, 3, -29.44));
   if (k == 118) return(xsVectorSet(114.38, 3, -29.41));
   if (k == 119) return(xsVectorSet(111.38, 3, -29.34));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_6(int k = 0)
{
   if (k == 120) return(xsVectorSet(108.38, 3, -29.25));
   if (k == 121) return(xsVectorSet(105.38, 0, -29.17));
   if (k == 122) return(xsVectorSet(102.39, 0, -29.09));
   if (k == 123) return(xsVectorSet(99.39, 0, -28.98));
   if (k == 124) return(xsVectorSet(96.39, 0, -28.84));
   if (k == 125) return(xsVectorSet(93.39, 0, -28.72));
   if (k == 126) return(xsVectorSet(90.40, 0, -28.47));
   if (k == 127) return(xsVectorSet(87.43, 0, -28.10));
   if (k == 128) return(xsVectorSet(84.43, 0, -27.87));
   if (k == 129) return(xsVectorSet(81.45, 0, -27.53));
   if (k == 130) return(xsVectorSet(78.51, 0, -26.98));
   if (k == 131) return(xsVectorSet(75.87, 0, -26.28));
   if (k == 132) return(xsVectorSet(73.98, 0, -25.65));
   if (k == 133) return(xsVectorSet(73.13, 0, -25.32));
   if (k == 134) return(xsVectorSet(72.94, 0, -25.24));
   if (k == 135) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 136) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 137) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 138) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 139) return(xsVectorSet(72.93, 0, -25.24));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_7(int k = 0)
{
   if (k == 140) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 141) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 142) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 143) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 144) return(xsVectorSet(72.69, 0, -25.14));
   if (k == 145) return(xsVectorSet(71.76, 0, -24.75));
   if (k == 146) return(xsVectorSet(69.85, 0, -23.90));
   if (k == 147) return(xsVectorSet(67.30, 0, -22.75));
   if (k == 148) return(xsVectorSet(64.53, 0, -21.61));
   if (k == 149) return(xsVectorSet(61.67, 0, -20.72));
   if (k == 150) return(xsVectorSet(58.72, 0, -20.31));
   if (k == 151) return(xsVectorSet(55.75, 0, -20.47));
   if (k == 152) return(xsVectorSet(52.81, 0, -21.04));
   if (k == 153) return(xsVectorSet(49.79, 0, -21.49));
   if (k == 154) return(xsVectorSet(46.78, 0, -21.49));
   if (k == 155) return(xsVectorSet(43.89, 0, -20.89));
   if (k == 156) return(xsVectorSet(41.12, 0, -19.79));
   if (k == 157) return(xsVectorSet(38.31, 0, -18.61));
   if (k == 158) return(xsVectorSet(35.49, 0, -17.52));
   if (k == 159) return(xsVectorSet(32.65, 0, -16.57));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_8(int k = 0)
{
   if (k == 160) return(xsVectorSet(29.80, 0, -15.62));
   if (k == 161) return(xsVectorSet(27.22, 0, -14.07));
   if (k == 162) return(xsVectorSet(25.24, 0, -11.93));
   if (k == 163) return(xsVectorSet(23.75, 0, -9.36));
   if (k == 164) return(xsVectorSet(22.75, 0, -6.53));
   if (k == 165) return(xsVectorSet(21.44, 0, -3.71));
   if (k == 166) return(xsVectorSet(19.36, 0, -1.57));
   if (k == 167) return(xsVectorSet(16.94, 0, 0.11));
   if (k == 168) return(xsVectorSet(14.16, 0, 1.20));
   if (k == 169) return(xsVectorSet(11.20, 0, 1.57));
   if (k == 170) return(xsVectorSet(8.24, 0, 1.20));
   if (k == 171) return(xsVectorSet(5.47, 0, 0.12));
   if (k == 172) return(xsVectorSet(2.79, 0, -1.31));
   if (k == 173) return(xsVectorSet(-0.03, 0, -2.53));
   if (k == 174) return(xsVectorSet(-2.89, 0, -3.44));
   if (k == 175) return(xsVectorSet(-5.62, 0, -2.63));
   if (k == 176) return(xsVectorSet(-8.29, 0, -1.31));
   if (k == 177) return(xsVectorSet(-11.32, 0, -0.21));
   if (k == 178) return(xsVectorSet(-13.73, 0, 0.76));
   if (k == 179) return(xsVectorSet(-15.31, 0, 1.42));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_9(int k = 0)
{
   if (k == 180) return(xsVectorSet(-15.94, 0, 1.65));
   if (k == 181) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 182) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 183) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 184) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 185) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 186) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 187) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 188) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 189) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 190) return(xsVectorSet(-16.08, 0, 1.70));
   if (k == 191) return(xsVectorSet(-16.47, 0, 1.81));
   if (k == 192) return(xsVectorSet(-17.78, 0, 1.91));
   if (k == 193) return(xsVectorSet(-19.66, 0, 0.63));
   if (k == 194) return(xsVectorSet(-20.19, 0, -1.49));
   if (k == 195) return(xsVectorSet(-18.96, 0, -4.04));
   if (k == 196) return(xsVectorSet(-16.03, 0, -5.55));
   if (k == 197) return(xsVectorSet(-12.65, 0, -7.11));
   if (k == 198) return(xsVectorSet(-9.95, 0, -8.48));
   if (k == 199) return(xsVectorSet(-7.23, 0, -9.74));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_10(int k = 0)
{
   if (k == 200) return(xsVectorSet(-4.47, 0, -10.93));
   if (k == 201) return(xsVectorSet(-2.06, 0, -12.71));
   if (k == 202) return(xsVectorSet(-0.32, 0, -15.05));
   if (k == 203) return(xsVectorSet(1.33, 0, -17.60));
   if (k == 204) return(xsVectorSet(3.46, 0, -19.84));
   if (k == 205) return(xsVectorSet(6.01, 0, -21.27));
   if (k == 206) return(xsVectorSet(8.83, 0, -22.21));
   if (k == 207) return(xsVectorSet(11.81, 0, -22.43));
   if (k == 208) return(xsVectorSet(14.74, 0, -21.90));
   if (k == 209) return(xsVectorSet(17.46, 0, -20.67));
   if (k == 210) return(xsVectorSet(19.85, 0, -18.87));
   if (k == 211) return(xsVectorSet(22.34, 0, -17.06));
   if (k == 212) return(xsVectorSet(25.22, 0, -16.11));
   if (k == 213) return(xsVectorSet(28.13, 0, -15.86));
   if (k == 214) return(xsVectorSet(31.09, 0, -16.25));
   if (k == 215) return(xsVectorSet(33.98, 0, -17.12));
   if (k == 216) return(xsVectorSet(36.85, 0, -18.16));
   if (k == 217) return(xsVectorSet(39.64, 0, -19.31));
   if (k == 218) return(xsVectorSet(42.42, 0, -20.45));
   if (k == 219) return(xsVectorSet(45.30, 0, -21.31));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_11(int k = 0)
{
   if (k == 220) return(xsVectorSet(48.25, 0, -21.48));
   if (k == 221) return(xsVectorSet(51.20, 0, -21.13));
   if (k == 222) return(xsVectorSet(54.18, 0, -20.58));
   if (k == 223) return(xsVectorSet(57.21, 0, -20.22));
   if (k == 224) return(xsVectorSet(60.19, 0, -20.43));
   if (k == 225) return(xsVectorSet(63.04, 0, -21.19));
   if (k == 226) return(xsVectorSet(65.87, 0, -22.25));
   if (k == 227) return(xsVectorSet(68.64, 0, -23.46));
   if (k == 228) return(xsVectorSet(71.40, 0, -24.67));
   if (k == 229) return(xsVectorSet(74.20, 0, -25.76));
   if (k == 230) return(xsVectorSet(77.06, 0, -26.63));
   if (k == 231) return(xsVectorSet(79.99, 0, -27.25));
   if (k == 232) return(xsVectorSet(82.96, 0, -27.68));
   if (k == 233) return(xsVectorSet(85.95, 0, -27.97));
   if (k == 234) return(xsVectorSet(88.94, 0, -28.26));
   if (k == 235) return(xsVectorSet(91.92, 0, -28.62));
   if (k == 236) return(xsVectorSet(94.92, 0, -28.80));
   if (k == 237) return(xsVectorSet(97.91, 0, -28.87));
   if (k == 238) return(xsVectorSet(100.91, 0, -29.04));
   if (k == 239) return(xsVectorSet(103.91, 0, -29.13));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_12(int k = 0)
{
   if (k == 240) return(xsVectorSet(106.91, 0, -29.21));
   if (k == 241) return(xsVectorSet(109.91, 3, -29.30));
   if (k == 242) return(xsVectorSet(112.91, 3, -29.38));
   if (k == 243) return(xsVectorSet(115.91, 3, -29.43));
   if (k == 244) return(xsVectorSet(118.91, 3, -29.44));
   if (k == 245) return(xsVectorSet(121.91, 3, -29.46));
   if (k == 246) return(xsVectorSet(124.91, 3, -29.47));
   if (k == 247) return(xsVectorSet(127.91, 3, -29.47));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_13(int k = 0)
{
   if (k == 267) return(xsVectorSet(117.38, 3, -29.44));
   if (k == 268) return(xsVectorSet(114.38, 3, -29.41));
   if (k == 269) return(xsVectorSet(111.38, 3, -29.34));
   if (k == 270) return(xsVectorSet(108.38, 3, -29.25));
   if (k == 271) return(xsVectorSet(105.38, 0, -29.17));
   if (k == 272) return(xsVectorSet(102.39, 0, -29.09));
   if (k == 273) return(xsVectorSet(99.39, 0, -28.98));
   if (k == 274) return(xsVectorSet(96.39, 0, -28.84));
   if (k == 275) return(xsVectorSet(93.39, 0, -28.72));
   if (k == 276) return(xsVectorSet(90.40, 0, -28.47));
   if (k == 277) return(xsVectorSet(87.43, 0, -28.10));
   if (k == 278) return(xsVectorSet(84.43, 0, -27.87));
   if (k == 279) return(xsVectorSet(81.45, 0, -27.53));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(78.51, 0, -26.98));
   if (k == 281) return(xsVectorSet(75.87, 0, -26.28));
   if (k == 282) return(xsVectorSet(73.98, 0, -25.65));
   if (k == 283) return(xsVectorSet(73.13, 0, -25.32));
   if (k == 284) return(xsVectorSet(72.94, 0, -25.24));
   if (k == 285) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 286) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 287) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 288) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 289) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 290) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 291) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 292) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 293) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 294) return(xsVectorSet(72.69, 0, -25.14));
   if (k == 295) return(xsVectorSet(71.76, 0, -24.75));
   if (k == 296) return(xsVectorSet(69.85, 0, -23.90));
   if (k == 297) return(xsVectorSet(67.30, 0, -22.75));
   if (k == 298) return(xsVectorSet(64.53, 0, -21.61));
   if (k == 299) return(xsVectorSet(61.67, 0, -20.72));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5(int k = 0)
{
   if (k < 20) return(nose_5_0(k));
   if (k < 40) return(nose_5_1(k));
   if (k < 60) return(nose_5_2(k));
   if (k < 80) return(nose_5_3(k));
   if (k < 100) return(nose_5_4(k));
   if (k < 120) return(nose_5_5(k));
   if (k < 140) return(nose_5_6(k));
   if (k < 160) return(nose_5_7(k));
   if (k < 180) return(nose_5_8(k));
   if (k < 200) return(nose_5_9(k));
   if (k < 220) return(nose_5_10(k));
   if (k < 240) return(nose_5_11(k));
   if (k < 260) return(nose_5_12(k));
   if (k < 280) return(nose_5_13(k));
   if (k < 300) return(nose_5_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose(int v = 0, int k = 0)
{
   if (v == 1) return(nose_1(k));
   if (v == 3) return(nose_3(k));
   if (v == 4) return(nose_4(k));
   if (v == 5) return(nose_5(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(-3.37, 0.15, -3.65));
   if (k == 1) return(xsVectorSet(-3.98, 0.13, -3.82));
   if (k == 2) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 3) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 4) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 5) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 6) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 7) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 8) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 9) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 10) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 11) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 12) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 13) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 14) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 15) return(xsVectorSet(-4.12, 0.13, -3.85));
   if (k == 16) return(xsVectorSet(-4.54, 0.11, -3.94));
   if (k == 17) return(xsVectorSet(-5.86, 0.05, -4.18));
   if (k == 18) return(xsVectorSet(-8.16, -0.15, -4.46));
   if (k == 19) return(xsVectorSet(-10.36, -0.71, -4.86));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_1(int k = 0)
{
   if (k == 20) return(xsVectorSet(-11.92, -0.85, -5.95));
   if (k == 21) return(xsVectorSet(-12.07, -0.47, -8.39));
   if (k == 22) return(xsVectorSet(-10.44, -0.19, -10.77));
   if (k == 23) return(xsVectorSet(-8.11, -0.05, -12.62));
   if (k == 24) return(xsVectorSet(-5.59, 0.01, -14.25));
   if (k == 25) return(xsVectorSet(-3.07, 0.02, -15.88));
   if (k == 26) return(xsVectorSet(-0.59, 0.02, -17.56));
   if (k == 27) return(xsVectorSet(1.85, -0.01, -19.31));
   if (k == 28) return(xsVectorSet(4.30, -0.06, -21.03));
   if (k == 29) return(xsVectorSet(6.83, -0.13, -22.59));
   if (k == 30) return(xsVectorSet(9.52, -0.19, -23.78));
   if (k == 31) return(xsVectorSet(12.37, -0.22, -24.38));
   if (k == 32) return(xsVectorSet(15.28, -0.20, -24.25));
   if (k == 33) return(xsVectorSet(18.11, -0.15, -23.41));
   if (k == 34) return(xsVectorSet(20.75, -0.05, -22.02));
   if (k == 35) return(xsVectorSet(23.26, 0.09, -20.40));
   if (k == 36) return(xsVectorSet(25.79, 0.22, -18.97));
   if (k == 37) return(xsVectorSet(28.56, 0.25, -18.17));
   if (k == 38) return(xsVectorSet(31.47, 0.21, -18.21));
   if (k == 39) return(xsVectorSet(34.30, 0.14, -19.03));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_2(int k = 0)
{
   if (k == 40) return(xsVectorSet(36.97, 0.04, -20.37));
   if (k == 41) return(xsVectorSet(39.53, -0.06, -21.93));
   if (k == 42) return(xsVectorSet(42.12, -0.17, -23.35));
   if (k == 43) return(xsVectorSet(44.87, -0.22, -24.28));
   if (k == 44) return(xsVectorSet(47.78, -0.20, -24.49));
   if (k == 45) return(xsVectorSet(50.70, -0.12, -23.98));
   if (k == 46) return(xsVectorSet(53.52, 0.01, -22.99));
   if (k == 47) return(xsVectorSet(56.23, 0.23, -21.93));
   if (k == 48) return(xsVectorSet(58.99, 0.32, -21.45));
   if (k == 49) return(xsVectorSet(61.84, 0.20, -22.01));
   if (k == 50) return(xsVectorSet(64.50, 0.06, -23.35));
   if (k == 51) return(xsVectorSet(67.00, -0.04, -24.99));
   if (k == 52) return(xsVectorSet(69.53, -0.09, -26.58));
   if (k == 53) return(xsVectorSet(72.19, -0.11, -27.92));
   if (k == 54) return(xsVectorSet(75.00, -0.10, -28.90));
   if (k == 55) return(xsVectorSet(77.92, -0.08, -29.52));
   if (k == 56) return(xsVectorSet(80.90, -0.05, -29.83));
   if (k == 57) return(xsVectorSet(83.90, -0.02, -29.93));
   if (k == 58) return(xsVectorSet(86.90, 0, -29.94));
   if (k == 59) return(xsVectorSet(89.90, 0, -29.93));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(92.90, 0, -29.93));
   if (k == 61) return(xsVectorSet(95.90, -0.01, -29.93));
   if (k == 62) return(xsVectorSet(98.89, 0.03, -29.89));
   if (k == 63) return(xsVectorSet(101.88, 0.07, -29.92));
   if (k == 64) return(xsVectorSet(104.87, 0.02, -30.19));
   if (k == 65) return(xsVectorSet(107.84, -0.02, -30.58));
   if (k == 66) return(xsVectorSet(110.82, -0.03, -30.93));
   if (k == 67) return(xsVectorSet(113.81, -0.03, -31.17));
   if (k == 68) return(xsVectorSet(116.80, -0.02, -31.30));
   if (k == 69) return(xsVectorSet(119.80, -0.01, -31.36));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_5(int k = 0)
{
   if (k == 112) return(xsVectorSet(120.99, 0, -28.64));
   if (k == 113) return(xsVectorSet(117.99, 0.03, -28.70));
   if (k == 114) return(xsVectorSet(114.99, 0.03, -28.69));
   if (k == 115) return(xsVectorSet(111.99, 0, -28.56));
   if (k == 116) return(xsVectorSet(109.00, -0.01, -28.41));
   if (k == 117) return(xsVectorSet(106.00, -0.02, -28.29));
   if (k == 118) return(xsVectorSet(103.00, -0.02, -28.24));
   if (k == 119) return(xsVectorSet(100.00, 0.01, -28.27));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_6(int k = 0)
{
   if (k == 120) return(xsVectorSet(97.01, 0.07, -28.29));
   if (k == 121) return(xsVectorSet(94.03, 0.08, -28.12));
   if (k == 122) return(xsVectorSet(91.07, 0.03, -27.66));
   if (k == 123) return(xsVectorSet(88.13, -0.01, -27.06));
   if (k == 124) return(xsVectorSet(85.19, 0, -26.47));
   if (k == 125) return(xsVectorSet(82.25, 0.06, -25.89));
   if (k == 126) return(xsVectorSet(79.36, 0.09, -25.17));
   if (k == 127) return(xsVectorSet(76.54, 0.04, -24.15));
   if (k == 128) return(xsVectorSet(73.79, -0.02, -22.96));
   if (k == 129) return(xsVectorSet(71.03, -0.05, -21.79));
   if (k == 130) return(xsVectorSet(68.22, -0.08, -20.77));
   if (k == 131) return(xsVectorSet(65.34, -0.09, -20.00));
   if (k == 132) return(xsVectorSet(62.39, -0.07, -19.53));
   if (k == 133) return(xsVectorSet(59.40, -0.03, -19.32));
   if (k == 134) return(xsVectorSet(56.40, 0.02, -19.26));
   if (k == 135) return(xsVectorSet(53.40, 0.05, -19.18));
   if (k == 136) return(xsVectorSet(50.42, 0.07, -18.94));
   if (k == 137) return(xsVectorSet(47.47, 0.05, -18.47));
   if (k == 138) return(xsVectorSet(44.54, 0.01, -17.80));
   if (k == 139) return(xsVectorSet(41.64, -0.03, -17.05));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_7(int k = 0)
{
   if (k == 140) return(xsVectorSet(38.72, -0.07, -16.38));
   if (k == 141) return(xsVectorSet(35.78, -0.11, -15.94));
   if (k == 142) return(xsVectorSet(32.81, -0.12, -15.86));
   if (k == 143) return(xsVectorSet(29.86, -0.12, -16.20));
   if (k == 144) return(xsVectorSet(26.98, -0.10, -16.98));
   if (k == 145) return(xsVectorSet(24.23, -0.07, -18.13));
   if (k == 146) return(xsVectorSet(21.58, -0.04, -19.54));
   if (k == 147) return(xsVectorSet(19.03, -0.04, -21.10));
   if (k == 148) return(xsVectorSet(16.56, -0.06, -22.80));
   if (k == 149) return(xsVectorSet(14.23, -0.09, -24.66));
   if (k == 150) return(xsVectorSet(12.10, -0.10, -26.75));
   if (k == 151) return(xsVectorSet(10.23, -0.10, -29.07));
   if (k == 152) return(xsVectorSet(8.66, -0.07, -31.61));
   if (k == 153) return(xsVectorSet(7.33, -0.04, -34.29));
   if (k == 154) return(xsVectorSet(6.16, -0.03, -37.06));
   if (k == 155) return(xsVectorSet(5.12, -0.04, -39.87));
   if (k == 156) return(xsVectorSet(4.22, -0.07, -42.72));
   if (k == 157) return(xsVectorSet(3.53, -0.07, -45.63));
   if (k == 158) return(xsVectorSet(3.10, -0.04, -48.59));
   if (k == 159) return(xsVectorSet(2.86, 0.03, -51.58));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_8(int k = 0)
{
   if (k == 160) return(xsVectorSet(2.57, 0.18, -54.51));
   if (k == 161) return(xsVectorSet(1.91, 0.49, -57.07));
   if (k == 162) return(xsVectorSet(0.31, 0.51, -59.02));
   if (k == 163) return(xsVectorSet(-2.34, 0.29, -59.81));
   if (k == 164) return(xsVectorSet(-5.27, 0.02, -59.45));
   if (k == 165) return(xsVectorSet(-8.10, -0.24, -58.80));
   if (k == 171) return(xsVectorSet(-13.65, 0.30, -59.98));
   if (k == 172) return(xsVectorSet(-11.06, 0.32, -58.94));
   if (k == 173) return(xsVectorSet(-8.14, 0.14, -58.94));
   if (k == 174) return(xsVectorSet(-5.25, -0.10, -59.60));
   if (k == 175) return(xsVectorSet(-2.50, -0.37, -60.11));
   if (k == 176) return(xsVectorSet(0.09, -0.46, -59.72));
   if (k == 177) return(xsVectorSet(2.24, -0.36, -58.05));
   if (k == 178) return(xsVectorSet(3.50, -0.20, -55.45));
   if (k == 179) return(xsVectorSet(3.98, -0.01, -52.51));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_9(int k = 0)
{
   if (k == 180) return(xsVectorSet(4.24, 0.13, -49.56));
   if (k == 181) return(xsVectorSet(4.86, 0.12, -46.66));
   if (k == 182) return(xsVectorSet(5.93, 0.03, -43.86));
   if (k == 183) return(xsVectorSet(7.17, -0.03, -41.13));
   if (k == 184) return(xsVectorSet(8.34, -0.04, -38.38));
   if (k == 185) return(xsVectorSet(9.38, -0.01, -35.56));
   if (k == 186) return(xsVectorSet(10.37, 0.04, -32.74));
   if (k == 187) return(xsVectorSet(11.46, 0.10, -29.96));
   if (k == 188) return(xsVectorSet(12.81, 0.18, -27.34));
   if (k == 189) return(xsVectorSet(14.63, 0.18, -25.04));
   if (k == 190) return(xsVectorSet(16.93, 0.10, -23.16));
   if (k == 191) return(xsVectorSet(19.49, 0.05, -21.64));
   if (k == 192) return(xsVectorSet(21.88, 0.05, -20.44));
   if (k == 193) return(xsVectorSet(23.58, 0.08, -19.68));
   if (k == 194) return(xsVectorSet(24.31, 0.11, -19.38));
   if (k == 195) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 196) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 197) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 198) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 199) return(xsVectorSet(24.46, 0.11, -19.32));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_10(int k = 0)
{
   if (k == 200) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 201) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 202) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 203) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 204) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 205) return(xsVectorSet(24.47, 0.11, -19.31));
   if (k == 206) return(xsVectorSet(24.77, 0.12, -19.20));
   if (k == 207) return(xsVectorSet(25.83, 0.15, -18.83));
   if (k == 208) return(xsVectorSet(27.91, 0.20, -18.31));
   if (k == 209) return(xsVectorSet(30.65, 0.23, -18.15));
   if (k == 210) return(xsVectorSet(33.52, 0.17, -18.74));
   if (k == 211) return(xsVectorSet(36.24, 0.07, -19.95));
   if (k == 212) return(xsVectorSet(38.82, -0.03, -21.48));
   if (k == 213) return(xsVectorSet(41.38, -0.15, -22.98));
   if (k == 214) return(xsVectorSet(44.08, -0.22, -24.08));
   if (k == 215) return(xsVectorSet(46.95, -0.21, -24.51));
   if (k == 216) return(xsVectorSet(49.89, -0.14, -24.19));
   if (k == 217) return(xsVectorSet(52.74, -0.04, -23.30));
   if (k == 218) return(xsVectorSet(55.48, 0.16, -22.20));
   if (k == 219) return(xsVectorSet(58.20, 0.32, -21.49));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_11(int k = 0)
{
   if (k == 220) return(xsVectorSet(61.05, 0.24, -21.75));
   if (k == 221) return(xsVectorSet(63.77, 0.10, -22.92));
   if (k == 222) return(xsVectorSet(66.30, -0.01, -24.53));
   if (k == 223) return(xsVectorSet(68.81, -0.08, -26.16));
   if (k == 224) return(xsVectorSet(71.43, -0.11, -27.57));
   if (k == 225) return(xsVectorSet(74.20, -0.11, -28.66));
   if (k == 226) return(xsVectorSet(77.09, -0.09, -29.38));
   if (k == 227) return(xsVectorSet(80.06, -0.06, -29.77));
   if (k == 228) return(xsVectorSet(83.05, -0.03, -29.92));
   if (k == 229) return(xsVectorSet(86.05, 0, -29.94));
   if (k == 230) return(xsVectorSet(89.05, 0, -29.93));
   if (k == 231) return(xsVectorSet(92.05, 0, -29.93));
   if (k == 232) return(xsVectorSet(95.05, -0.01, -29.93));
   if (k == 233) return(xsVectorSet(98.05, 0.01, -29.90));
   if (k == 234) return(xsVectorSet(101.04, 0.07, -29.89));
   if (k == 235) return(xsVectorSet(104.03, 0.04, -30.10));
   if (k == 236) return(xsVectorSet(107.01, -0.01, -30.47));
   if (k == 237) return(xsVectorSet(109.98, -0.03, -30.84));
   if (k == 238) return(xsVectorSet(112.97, -0.03, -31.11));
   if (k == 239) return(xsVectorSet(115.96, -0.02, -31.27));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_12(int k = 0)
{
   if (k == 240) return(xsVectorSet(118.96, -0.01, -31.34));
   if (k == 241) return(xsVectorSet(121.96, 0, -31.37));
   if (k == 254) return(xsVectorSet(121.74, 0, -28.62));
   if (k == 255) return(xsVectorSet(118.74, 0.02, -28.69));
   if (k == 256) return(xsVectorSet(115.74, 0.03, -28.70));
   if (k == 257) return(xsVectorSet(112.74, 0.01, -28.60));
   if (k == 258) return(xsVectorSet(109.75, -0.01, -28.45));
   if (k == 259) return(xsVectorSet(106.75, -0.02, -28.32));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_13(int k = 0)
{
   if (k == 260) return(xsVectorSet(103.75, -0.02, -28.25));
   if (k == 261) return(xsVectorSet(100.75, 0, -28.25));
   if (k == 262) return(xsVectorSet(97.76, 0.06, -28.30));
   if (k == 263) return(xsVectorSet(94.77, 0.08, -28.19));
   if (k == 264) return(xsVectorSet(91.81, 0.04, -27.79));
   if (k == 265) return(xsVectorSet(88.86, 0, -27.21));
   if (k == 266) return(xsVectorSet(85.92, -0.01, -26.61));
   if (k == 267) return(xsVectorSet(82.98, 0.04, -26.04));
   if (k == 268) return(xsVectorSet(80.07, 0.09, -25.38));
   if (k == 269) return(xsVectorSet(77.24, 0.05, -24.43));
   if (k == 270) return(xsVectorSet(74.47, 0, -23.26));
   if (k == 271) return(xsVectorSet(71.72, -0.04, -22.07));
   if (k == 272) return(xsVectorSet(68.93, -0.07, -21.00));
   if (k == 273) return(xsVectorSet(66.07, -0.09, -20.16));
   if (k == 274) return(xsVectorSet(63.13, -0.08, -19.62));
   if (k == 275) return(xsVectorSet(60.15, -0.04, -19.35));
   if (k == 276) return(xsVectorSet(57.15, 0, -19.27));
   if (k == 277) return(xsVectorSet(54.15, 0.04, -19.20));
   if (k == 278) return(xsVectorSet(51.17, 0.06, -19.01));
   if (k == 279) return(xsVectorSet(48.20, 0.05, -18.61));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(45.26, 0.01, -18.02));
   if (k == 281) return(xsVectorSet(42.34, -0.02, -17.34));
   if (k == 282) return(xsVectorSet(39.40, -0.02, -16.71));
   if (k == 283) return(xsVectorSet(36.46, 0.03, -16.16));
   if (k == 284) return(xsVectorSet(33.56, 0.16, -15.56));
   if (k == 285) return(xsVectorSet(30.85, 0.25, -14.57));
   if (k == 286) return(xsVectorSet(28.51, 0.23, -12.88));
   if (k == 287) return(xsVectorSet(26.70, 0.11, -10.54));
   if (k == 288) return(xsVectorSet(25.30, -0.05, -7.90));
   if (k == 289) return(xsVectorSet(23.89, -0.21, -5.33));
   if (k == 290) return(xsVectorSet(22.03, -0.23, -3.12));
   if (k == 291) return(xsVectorSet(19.58, -0.04, -1.46));
   if (k == 292) return(xsVectorSet(16.93, -0.07, -0.08));
   if (k == 293) return(xsVectorSet(14.28, -0.22, 1.14));
   if (k == 294) return(xsVectorSet(11.44, -0.21, 1.74));
   if (k == 295) return(xsVectorSet(8.50, -0.17, 1.60));
   if (k == 296) return(xsVectorSet(5.65, -0.14, 0.81));
   if (k == 297) return(xsVectorSet(2.95, -0.05, -0.47));
   if (k == 298) return(xsVectorSet(0.42, 0.10, -1.96));
   if (k == 299) return(xsVectorSet(-1.83, 0.17, -3.10));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1(int k = 0)
{
   if (k < 20) return(tail_1_0(k));
   if (k < 40) return(tail_1_1(k));
   if (k < 60) return(tail_1_2(k));
   if (k < 80) return(tail_1_3(k));
   if (k < 100) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 120) return(tail_1_5(k));
   if (k < 140) return(tail_1_6(k));
   if (k < 160) return(tail_1_7(k));
   if (k < 180) return(tail_1_8(k));
   if (k < 200) return(tail_1_9(k));
   if (k < 220) return(tail_1_10(k));
   if (k < 240) return(tail_1_11(k));
   if (k < 260) return(tail_1_12(k));
   if (k < 280) return(tail_1_13(k));
   if (k < 300) return(tail_1_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(36.59, -0.10, -16.03));
   if (k == 1) return(xsVectorSet(36.58, -0.10, -16.03));
   if (k == 2) return(xsVectorSet(36.45, -0.10, -16.02));
   if (k == 3) return(xsVectorSet(35.71, -0.11, -15.94));
   if (k == 4) return(xsVectorSet(33.92, -0.12, -15.84));
   if (k == 5) return(xsVectorSet(31.30, -0.13, -15.97));
   if (k == 6) return(xsVectorSet(28.41, -0.12, -16.54));
   if (k == 7) return(xsVectorSet(25.59, -0.09, -17.52));
   if (k == 8) return(xsVectorSet(22.89, -0.05, -18.81));
   if (k == 9) return(xsVectorSet(20.30, -0.04, -20.31));
   if (k == 10) return(xsVectorSet(17.78, -0.05, -21.93));
   if (k == 11) return(xsVectorSet(15.37, -0.08, -23.71));
   if (k == 12) return(xsVectorSet(13.13, -0.10, -25.67));
   if (k == 13) return(xsVectorSet(11.13, -0.10, -27.88));
   if (k == 14) return(xsVectorSet(9.41, -0.09, -30.32));
   if (k == 15) return(xsVectorSet(7.97, -0.06, -32.94));
   if (k == 16) return(xsVectorSet(6.73, -0.04, -35.67));
   if (k == 17) return(xsVectorSet(5.63, -0.04, -38.46));
   if (k == 18) return(xsVectorSet(4.65, -0.06, -41.29));
   if (k == 19) return(xsVectorSet(3.84, -0.07, -44.17));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_1(int k = 0)
{
   if (k == 20) return(xsVectorSet(3.29, -0.06, -47.10));
   if (k == 21) return(xsVectorSet(2.97, -0.01, -50.09));
   if (k == 22) return(xsVectorSet(2.74, 0.09, -53.06));
   if (k == 23) return(xsVectorSet(2.31, 0.34, -55.86));
   if (k == 24) return(xsVectorSet(1.27, 0.54, -58.14));
   if (k == 25) return(xsVectorSet(-0.92, 0.41, -59.59));
   if (k == 26) return(xsVectorSet(-3.81, 0.16, -59.73));
   if (k == 27) return(xsVectorSet(-6.70, -0.12, -59.10));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_2(int k = 0)
{
   if (k == 57) return(xsVectorSet(-14.24, 0.28, -60.37));
   if (k == 58) return(xsVectorSet(-11.75, 0.34, -59.10));
   if (k == 59) return(xsVectorSet(-8.88, 0.20, -58.85));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(-5.96, -0.04, -59.42));
   if (k == 61) return(xsVectorSet(-3.17, -0.31, -60.04));
   if (k == 62) return(xsVectorSet(-0.54, -0.46, -59.93));
   if (k == 63) return(xsVectorSet(1.78, -0.40, -58.58));
   if (k == 64) return(xsVectorSet(3.27, -0.24, -56.16));
   if (k == 65) return(xsVectorSet(3.90, -0.06, -53.26));
   if (k == 66) return(xsVectorSet(4.16, 0.11, -50.29));
   if (k == 67) return(xsVectorSet(4.66, 0.14, -47.37));
   if (k == 68) return(xsVectorSet(5.63, 0.05, -44.55));
   if (k == 69) return(xsVectorSet(6.86, -0.02, -41.82));
   if (k == 70) return(xsVectorSet(8.06, -0.04, -39.07));
   if (k == 71) return(xsVectorSet(9.13, -0.02, -36.27));
   if (k == 72) return(xsVectorSet(10.12, 0.03, -33.44));
   if (k == 73) return(xsVectorSet(11.17, 0.08, -30.64));
   if (k == 74) return(xsVectorSet(12.44, 0.16, -27.97));
   if (k == 75) return(xsVectorSet(14.12, 0.19, -25.58));
   if (k == 76) return(xsVectorSet(16.32, 0.12, -23.59));
   if (k == 77) return(xsVectorSet(18.85, 0.06, -21.99));
   if (k == 78) return(xsVectorSet(21.51, 0.05, -20.62));
   if (k == 79) return(xsVectorSet(24.24, 0.10, -19.41));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_4(int k = 0)
{
   if (k == 80) return(xsVectorSet(27.04, 0.18, -18.49));
   if (k == 81) return(xsVectorSet(29.92, 0.23, -18.13));
   if (k == 82) return(xsVectorSet(32.81, 0.19, -18.52));
   if (k == 83) return(xsVectorSet(35.58, 0.10, -19.60));
   if (k == 84) return(xsVectorSet(38.18, 0, -21.09));
   if (k == 85) return(xsVectorSet(40.73, -0.12, -22.63));
   if (k == 86) return(xsVectorSet(43.38, -0.21, -23.86));
   if (k == 87) return(xsVectorSet(46.22, -0.22, -24.47));
   if (k == 88) return(xsVectorSet(49.16, -0.16, -24.33));
   if (k == 89) return(xsVectorSet(52.03, -0.07, -23.56));
   if (k == 90) return(xsVectorSet(54.81, 0.10, -22.47));
   if (k == 91) return(xsVectorSet(57.50, 0.31, -21.60));
   if (k == 92) return(xsVectorSet(60.34, 0.27, -21.59));
   if (k == 93) return(xsVectorSet(63.11, 0.13, -22.57));
   if (k == 94) return(xsVectorSet(65.68, 0.01, -24.11));
   if (k == 95) return(xsVectorSet(68.17, -0.07, -25.76));
   if (k == 96) return(xsVectorSet(70.76, -0.10, -27.25));
   if (k == 97) return(xsVectorSet(73.49, -0.11, -28.42));
   if (k == 98) return(xsVectorSet(76.36, -0.09, -29.23));
   if (k == 99) return(xsVectorSet(79.31, -0.07, -29.70));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_5(int k = 0)
{
   if (k == 100) return(xsVectorSet(82.30, -0.04, -29.90));
   if (k == 101) return(xsVectorSet(85.30, -0.01, -29.94));
   if (k == 102) return(xsVectorSet(88.30, 0, -29.93));
   if (k == 103) return(xsVectorSet(91.30, 0, -29.93));
   if (k == 104) return(xsVectorSet(94.30, -0.01, -29.93));
   if (k == 105) return(xsVectorSet(97.30, 0, -29.91));
   if (k == 106) return(xsVectorSet(100.30, 0.06, -29.88));
   if (k == 107) return(xsVectorSet(103.28, 0.05, -30.02));
   if (k == 108) return(xsVectorSet(106.26, 0, -30.37));
   if (k == 109) return(xsVectorSet(109.24, -0.03, -30.76));
   if (k == 110) return(xsVectorSet(112.22, -0.03, -31.06));
   if (k == 111) return(xsVectorSet(115.21, -0.02, -31.24));
   if (k == 112) return(xsVectorSet(118.21, -0.01, -31.33));
   if (k == 113) return(xsVectorSet(121.21, -0.01, -31.37));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_7(int k = 0)
{
   if (k == 142) return(xsVectorSet(121.74, 0, -28.62));
   if (k == 143) return(xsVectorSet(118.74, 0.02, -28.69));
   if (k == 144) return(xsVectorSet(115.74, 0.03, -28.70));
   if (k == 145) return(xsVectorSet(112.74, 0.01, -28.60));
   if (k == 146) return(xsVectorSet(109.75, -0.01, -28.45));
   if (k == 147) return(xsVectorSet(106.75, -0.02, -28.32));
   if (k == 148) return(xsVectorSet(103.75, -0.02, -28.25));
   if (k == 149) return(xsVectorSet(100.75, 0, -28.25));
   if (k == 150) return(xsVectorSet(97.76, 0.06, -28.30));
   if (k == 151) return(xsVectorSet(94.77, 0.08, -28.19));
   if (k == 152) return(xsVectorSet(91.81, 0.04, -27.79));
   if (k == 153) return(xsVectorSet(88.86, 0, -27.21));
   if (k == 154) return(xsVectorSet(85.92, -0.01, -26.61));
   if (k == 155) return(xsVectorSet(82.98, 0.04, -26.04));
   if (k == 156) return(xsVectorSet(80.07, 0.09, -25.38));
   if (k == 157) return(xsVectorSet(77.24, 0.05, -24.43));
   if (k == 158) return(xsVectorSet(74.47, 0, -23.26));
   if (k == 159) return(xsVectorSet(71.87, -0.04, -22.13));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_8(int k = 0)
{
   if (k == 160) return(xsVectorSet(69.82, -0.06, -21.32));
   if (k == 161) return(xsVectorSet(68.74, -0.07, -20.94));
   if (k == 162) return(xsVectorSet(68.43, -0.08, -20.83));
   if (k == 163) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 164) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 165) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 166) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 167) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 168) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 169) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 170) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 171) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 172) return(xsVectorSet(68.27, -0.08, -20.78));
   if (k == 173) return(xsVectorSet(67.51, -0.08, -20.55));
   if (k == 174) return(xsVectorSet(65.73, -0.09, -20.08));
   if (k == 175) return(xsVectorSet(63.11, -0.07, -19.61));
   if (k == 176) return(xsVectorSet(60.15, -0.04, -19.35));
   if (k == 177) return(xsVectorSet(57.15, 0, -19.27));
   if (k == 178) return(xsVectorSet(54.15, 0.04, -19.20));
   if (k == 179) return(xsVectorSet(51.17, 0.06, -19.01));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_9(int k = 0)
{
   if (k == 180) return(xsVectorSet(48.20, 0.05, -18.61));
   if (k == 181) return(xsVectorSet(45.26, 0.01, -18.02));
   if (k == 182) return(xsVectorSet(42.34, -0.02, -17.34));
   if (k == 183) return(xsVectorSet(39.40, -0.02, -16.71));
   if (k == 184) return(xsVectorSet(36.46, 0.03, -16.16));
   if (k == 185) return(xsVectorSet(33.56, 0.16, -15.56));
   if (k == 186) return(xsVectorSet(30.85, 0.25, -14.57));
   if (k == 187) return(xsVectorSet(28.51, 0.23, -12.88));
   if (k == 188) return(xsVectorSet(26.70, 0.11, -10.54));
   if (k == 189) return(xsVectorSet(25.30, -0.05, -7.90));
   if (k == 190) return(xsVectorSet(23.89, -0.21, -5.33));
   if (k == 191) return(xsVectorSet(22.03, -0.23, -3.12));
   if (k == 192) return(xsVectorSet(19.58, -0.04, -1.46));
   if (k == 193) return(xsVectorSet(16.93, -0.07, -0.08));
   if (k == 194) return(xsVectorSet(14.28, -0.22, 1.14));
   if (k == 195) return(xsVectorSet(11.44, -0.21, 1.74));
   if (k == 196) return(xsVectorSet(8.50, -0.17, 1.60));
   if (k == 197) return(xsVectorSet(5.65, -0.14, 0.81));
   if (k == 198) return(xsVectorSet(2.95, -0.05, -0.47));
   if (k == 199) return(xsVectorSet(0.38, 0.10, -1.98));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_10(int k = 0)
{
   if (k == 200) return(xsVectorSet(-2.26, 0.17, -3.27));
   if (k == 201) return(xsVectorSet(-5.13, 0.09, -4.06));
   if (k == 202) return(xsVectorSet(-8.06, -0.13, -4.45));
   if (k == 203) return(xsVectorSet(-10.36, -0.71, -4.86));
   if (k == 204) return(xsVectorSet(-11.92, -0.85, -5.95));
   if (k == 205) return(xsVectorSet(-12.07, -0.47, -8.39));
   if (k == 206) return(xsVectorSet(-10.44, -0.19, -10.77));
   if (k == 207) return(xsVectorSet(-8.11, -0.05, -12.62));
   if (k == 208) return(xsVectorSet(-5.59, 0.01, -14.25));
   if (k == 209) return(xsVectorSet(-3.07, 0.02, -15.88));
   if (k == 210) return(xsVectorSet(-0.59, 0.02, -17.56));
   if (k == 211) return(xsVectorSet(1.85, -0.01, -19.31));
   if (k == 212) return(xsVectorSet(4.30, -0.06, -21.03));
   if (k == 213) return(xsVectorSet(6.83, -0.13, -22.59));
   if (k == 214) return(xsVectorSet(9.52, -0.19, -23.78));
   if (k == 215) return(xsVectorSet(12.37, -0.22, -24.38));
   if (k == 216) return(xsVectorSet(15.28, -0.20, -24.25));
   if (k == 217) return(xsVectorSet(18.11, -0.15, -23.41));
   if (k == 218) return(xsVectorSet(20.75, -0.05, -22.02));
   if (k == 219) return(xsVectorSet(23.26, 0.09, -20.40));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_11(int k = 0)
{
   if (k == 220) return(xsVectorSet(25.79, 0.22, -18.97));
   if (k == 221) return(xsVectorSet(28.56, 0.25, -18.17));
   if (k == 222) return(xsVectorSet(31.47, 0.21, -18.21));
   if (k == 223) return(xsVectorSet(34.30, 0.14, -19.03));
   if (k == 224) return(xsVectorSet(36.97, 0.04, -20.37));
   if (k == 225) return(xsVectorSet(39.53, -0.06, -21.93));
   if (k == 226) return(xsVectorSet(42.12, -0.17, -23.35));
   if (k == 227) return(xsVectorSet(44.87, -0.22, -24.28));
   if (k == 228) return(xsVectorSet(47.78, -0.20, -24.49));
   if (k == 229) return(xsVectorSet(50.70, -0.12, -23.98));
   if (k == 230) return(xsVectorSet(53.52, 0.01, -22.99));
   if (k == 231) return(xsVectorSet(56.23, 0.23, -21.93));
   if (k == 232) return(xsVectorSet(58.99, 0.32, -21.45));
   if (k == 233) return(xsVectorSet(61.84, 0.20, -22.01));
   if (k == 234) return(xsVectorSet(64.50, 0.06, -23.35));
   if (k == 235) return(xsVectorSet(67.00, -0.04, -24.99));
   if (k == 236) return(xsVectorSet(69.53, -0.09, -26.58));
   if (k == 237) return(xsVectorSet(72.19, -0.11, -27.92));
   if (k == 238) return(xsVectorSet(75.00, -0.10, -28.90));
   if (k == 239) return(xsVectorSet(77.92, -0.08, -29.52));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_12(int k = 0)
{
   if (k == 240) return(xsVectorSet(80.90, -0.05, -29.83));
   if (k == 241) return(xsVectorSet(83.90, -0.02, -29.93));
   if (k == 242) return(xsVectorSet(86.90, 0, -29.94));
   if (k == 243) return(xsVectorSet(89.90, 0, -29.93));
   if (k == 244) return(xsVectorSet(92.90, 0, -29.93));
   if (k == 245) return(xsVectorSet(95.90, -0.01, -29.93));
   if (k == 246) return(xsVectorSet(98.89, 0.03, -29.89));
   if (k == 247) return(xsVectorSet(101.88, 0.07, -29.92));
   if (k == 248) return(xsVectorSet(104.87, 0.02, -30.19));
   if (k == 249) return(xsVectorSet(107.84, -0.02, -30.58));
   if (k == 250) return(xsVectorSet(110.82, -0.03, -30.93));
   if (k == 251) return(xsVectorSet(113.81, -0.03, -31.17));
   if (k == 252) return(xsVectorSet(116.80, -0.02, -31.30));
   if (k == 253) return(xsVectorSet(119.80, -0.01, -31.36));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_13(int k = 0)
{
   if (k == 262) return(xsVectorSet(122.48, -0.01, -28.60));
   if (k == 263) return(xsVectorSet(119.49, 0.02, -28.67));
   if (k == 264) return(xsVectorSet(116.49, 0.03, -28.71));
   if (k == 265) return(xsVectorSet(113.49, 0.01, -28.63));
   if (k == 266) return(xsVectorSet(110.49, -0.01, -28.49));
   if (k == 267) return(xsVectorSet(107.50, -0.02, -28.35));
   if (k == 268) return(xsVectorSet(104.50, -0.02, -28.26));
   if (k == 269) return(xsVectorSet(101.50, -0.01, -28.25));
   if (k == 270) return(xsVectorSet(98.50, 0.04, -28.29));
   if (k == 271) return(xsVectorSet(95.52, 0.09, -28.24));
   if (k == 272) return(xsVectorSet(92.55, 0.05, -27.92));
   if (k == 273) return(xsVectorSet(89.60, 0.01, -27.36));
   if (k == 274) return(xsVectorSet(86.66, -0.01, -26.76));
   if (k == 275) return(xsVectorSet(83.72, 0.02, -26.18));
   if (k == 276) return(xsVectorSet(80.79, 0.09, -25.57));
   if (k == 277) return(xsVectorSet(77.94, 0.07, -24.69));
   if (k == 278) return(xsVectorSet(75.16, 0.01, -23.56));
   if (k == 279) return(xsVectorSet(72.41, -0.04, -22.36));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(69.64, -0.07, -21.25));
   if (k == 281) return(xsVectorSet(66.79, -0.09, -20.35));
   if (k == 282) return(xsVectorSet(63.87, -0.08, -19.72));
   if (k == 283) return(xsVectorSet(60.89, -0.05, -19.40));
   if (k == 284) return(xsVectorSet(57.90, -0.01, -19.28));
   if (k == 285) return(xsVectorSet(54.90, 0.04, -19.23));
   if (k == 286) return(xsVectorSet(51.91, 0.06, -19.09));
   if (k == 287) return(xsVectorSet(48.94, 0.06, -18.73));
   if (k == 288) return(xsVectorSet(46.00, 0.03, -18.15));
   if (k == 289) return(xsVectorSet(43.09, -0.01, -17.43));
   if (k == 290) return(xsVectorSet(40.32, -0.05, -16.73));
   if (k == 291) return(xsVectorSet(38.13, -0.08, -16.27));
   if (k == 292) return(xsVectorSet(36.95, -0.09, -16.08));
   if (k == 293) return(xsVectorSet(36.61, -0.10, -16.04));
   if (k == 294) return(xsVectorSet(36.59, -0.10, -16.03));
   if (k == 295) return(xsVectorSet(36.59, -0.10, -16.03));
   if (k == 296) return(xsVectorSet(36.59, -0.10, -16.03));
   if (k == 297) return(xsVectorSet(36.59, -0.10, -16.03));
   if (k == 298) return(xsVectorSet(36.59, -0.10, -16.03));
   if (k == 299) return(xsVectorSet(36.59, -0.10, -16.03));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3(int k = 0)
{
   if (k < 20) return(tail_3_0(k));
   if (k < 40) return(tail_3_1(k));
   if (k < 60) return(tail_3_2(k));
   if (k < 80) return(tail_3_3(k));
   if (k < 100) return(tail_3_4(k));
   if (k < 120) return(tail_3_5(k));
   if (k < 140) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 160) return(tail_3_7(k));
   if (k < 180) return(tail_3_8(k));
   if (k < 200) return(tail_3_9(k));
   if (k < 220) return(tail_3_10(k));
   if (k < 240) return(tail_3_11(k));
   if (k < 260) return(tail_3_12(k));
   if (k < 280) return(tail_3_13(k));
   if (k < 300) return(tail_3_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(-2.25, 0, -59.64));
   if (k == 1) return(xsVectorSet(-5.17, 0, -59.31));
   if (k == 2) return(xsVectorSet(-8.05, 0, -58.71));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_1(int k = 0)
{
   if (k == 38) return(xsVectorSet(-12.45, 0, -59.36));
   if (k == 39) return(xsVectorSet(-9.70, 0, -58.89));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_2(int k = 0)
{
   if (k == 40) return(xsVectorSet(-6.77, 0, -59.33));
   if (k == 41) return(xsVectorSet(-3.90, 0, -60.00));
   if (k == 42) return(xsVectorSet(-1.20, 0, -60.08));
   if (k == 43) return(xsVectorSet(1.15, 0, -59.02));
   if (k == 44) return(xsVectorSet(2.82, 0, -56.85));
   if (k == 45) return(xsVectorSet(3.66, 0, -54.06));
   if (k == 46) return(xsVectorSet(3.99, 0, -51.09));
   if (k == 47) return(xsVectorSet(4.44, 0, -48.16));
   if (k == 48) return(xsVectorSet(5.34, 0, -45.32));
   if (k == 49) return(xsVectorSet(6.55, 0, -42.58));
   if (k == 50) return(xsVectorSet(7.76, 0, -39.84));
   if (k == 51) return(xsVectorSet(8.85, 0, -37.04));
   if (k == 52) return(xsVectorSet(9.84, 0, -34.21));
   if (k == 53) return(xsVectorSet(10.86, 0, -31.40));
   if (k == 54) return(xsVectorSet(12.07, 0, -28.68));
   if (k == 55) return(xsVectorSet(13.63, 0, -26.21));
   if (k == 56) return(xsVectorSet(15.71, 0, -24.14));
   if (k == 57) return(xsVectorSet(18.16, 0, -22.46));
   if (k == 58) return(xsVectorSet(20.79, 0, -21.02));
   if (k == 59) return(xsVectorSet(23.49, 0, -19.74));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(26.27, 0, -18.71));
   if (k == 61) return(xsVectorSet(29.13, 0, -18.19));
   if (k == 62) return(xsVectorSet(32.01, 0, -18.39));
   if (k == 63) return(xsVectorSet(34.80, 0, -19.32));
   if (k == 64) return(xsVectorSet(37.44, 0, -20.72));
   if (k == 65) return(xsVectorSet(39.96, 0, -22.23));
   if (k == 66) return(xsVectorSet(42.14, 0, -23.37));
   if (k == 67) return(xsVectorSet(43.53, 0, -23.91));
   if (k == 68) return(xsVectorSet(44.04, 0, -24.06));
   if (k == 69) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 70) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 71) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 72) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 73) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 74) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 75) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 76) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 77) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 78) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 79) return(xsVectorSet(44.16, 0, -24.09));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_4(int k = 0)
{
   if (k == 80) return(xsVectorSet(44.64, 0, -24.21));
   if (k == 81) return(xsVectorSet(46.04, 0, -24.42));
   if (k == 82) return(xsVectorSet(48.41, 0, -24.37));
   if (k == 83) return(xsVectorSet(51.23, 0, -23.75));
   if (k == 84) return(xsVectorSet(54.04, 0, -22.71));
   if (k == 85) return(xsVectorSet(56.78, 0, -21.72));
   if (k == 86) return(xsVectorSet(59.55, 0, -21.51));
   if (k == 87) return(xsVectorSet(62.33, 0, -22.30));
   if (k == 88) return(xsVectorSet(64.94, 0, -23.73));
   if (k == 89) return(xsVectorSet(67.46, 0, -25.36));
   if (k == 90) return(xsVectorSet(70.03, 0, -26.88));
   if (k == 91) return(xsVectorSet(72.73, 0, -28.12));
   if (k == 92) return(xsVectorSet(75.57, 0, -29.02));
   if (k == 93) return(xsVectorSet(78.50, 0, -29.56));
   if (k == 94) return(xsVectorSet(81.48, 0, -29.83));
   if (k == 95) return(xsVectorSet(84.48, 0, -29.91));
   if (k == 96) return(xsVectorSet(87.48, 0, -29.92));
   if (k == 97) return(xsVectorSet(90.48, 0, -29.93));
   if (k == 98) return(xsVectorSet(93.48, 0, -29.93));
   if (k == 99) return(xsVectorSet(96.48, 0, -29.92));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_5(int k = 0)
{
   if (k == 100) return(xsVectorSet(99.48, 0, -29.87));
   if (k == 101) return(xsVectorSet(102.46, 0, -29.96));
   if (k == 102) return(xsVectorSet(105.44, 0, -30.29));
   if (k == 103) return(xsVectorSet(108.42, 0, -30.67));
   if (k == 104) return(xsVectorSet(111.40, 0, -30.99));
   if (k == 105) return(xsVectorSet(114.39, 0, -31.19));
   if (k == 106) return(xsVectorSet(117.39, 0, -31.30));
   if (k == 107) return(xsVectorSet(120.39, 0, -31.35));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_12(int k = 0)
{
   if (k == 249) return(xsVectorSet(121.06, 0, -28.64));
   if (k == 250) return(xsVectorSet(118.06, 0, -28.71));
   if (k == 251) return(xsVectorSet(115.06, 0, -28.68));
   if (k == 252) return(xsVectorSet(112.07, 0, -28.56));
   if (k == 253) return(xsVectorSet(109.07, 0, -28.41));
   if (k == 254) return(xsVectorSet(106.07, 0, -28.29));
   if (k == 255) return(xsVectorSet(103.07, 0, -28.25));
   if (k == 256) return(xsVectorSet(100.08, 0, -28.27));
   if (k == 257) return(xsVectorSet(97.08, 0, -28.30));
   if (k == 258) return(xsVectorSet(94.10, 0, -28.11));
   if (k == 259) return(xsVectorSet(91.15, 0, -27.65));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_13(int k = 0)
{
   if (k == 260) return(xsVectorSet(88.21, 0, -27.05));
   if (k == 261) return(xsVectorSet(85.26, 0, -26.47));
   if (k == 262) return(xsVectorSet(82.32, 0, -25.91));
   if (k == 263) return(xsVectorSet(79.43, 0, -25.19));
   if (k == 264) return(xsVectorSet(76.62, 0, -24.15));
   if (k == 265) return(xsVectorSet(73.86, 0, -22.97));
   if (k == 266) return(xsVectorSet(71.10, 0, -21.81));
   if (k == 267) return(xsVectorSet(68.29, 0, -20.79));
   if (k == 268) return(xsVectorSet(65.41, 0, -20.03));
   if (k == 269) return(xsVectorSet(62.46, 0, -19.56));
   if (k == 270) return(xsVectorSet(59.47, 0, -19.35));
   if (k == 271) return(xsVectorSet(56.47, 0, -19.28));
   if (k == 272) return(xsVectorSet(53.48, 0, -19.19));
   if (k == 273) return(xsVectorSet(50.49, 0, -18.94));
   if (k == 274) return(xsVectorSet(47.54, 0, -18.47));
   if (k == 275) return(xsVectorSet(44.62, 0, -17.80));
   if (k == 276) return(xsVectorSet(41.71, 0, -17.06));
   if (k == 277) return(xsVectorSet(38.79, 0, -16.39));
   if (k == 278) return(xsVectorSet(35.85, 0, -15.96));
   if (k == 279) return(xsVectorSet(32.88, 0, -15.88));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(29.93, 0, -16.22));
   if (k == 281) return(xsVectorSet(27.07, 0, -17.00));
   if (k == 282) return(xsVectorSet(24.31, 0, -18.14));
   if (k == 283) return(xsVectorSet(21.66, 0, -19.53));
   if (k == 284) return(xsVectorSet(19.10, 0, -21.08));
   if (k == 285) return(xsVectorSet(16.63, 0, -22.77));
   if (k == 286) return(xsVectorSet(14.29, 0, -24.63));
   if (k == 287) return(xsVectorSet(12.16, 0, -26.71));
   if (k == 288) return(xsVectorSet(10.30, 0, -29.03));
   if (k == 289) return(xsVectorSet(8.73, 0, -31.56));
   if (k == 290) return(xsVectorSet(7.39, 0, -34.24));
   if (k == 291) return(xsVectorSet(6.21, 0, -37.00));
   if (k == 292) return(xsVectorSet(5.16, 0, -39.80));
   if (k == 293) return(xsVectorSet(4.25, 0, -42.65));
   if (k == 294) return(xsVectorSet(3.56, 0, -45.56));
   if (k == 295) return(xsVectorSet(3.14, 0, -48.52));
   if (k == 296) return(xsVectorSet(2.89, 0, -51.51));
   if (k == 297) return(xsVectorSet(2.59, 0, -54.47));
   if (k == 298) return(xsVectorSet(1.92, 0, -57.08));
   if (k == 299) return(xsVectorSet(0.33, 0, -58.92));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4(int k = 0)
{
   if (k < 20) return(tail_4_0(k));
   if (k < 40) return(tail_4_1(k));
   if (k < 60) return(tail_4_2(k));
   if (k < 80) return(tail_4_3(k));
   if (k < 100) return(tail_4_4(k));
   if (k < 120) return(tail_4_5(k));
   if (k < 140) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 160) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 180) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 200) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 220) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 240) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 260) return(tail_4_12(k));
   if (k < 280) return(tail_4_13(k));
   if (k < 300) return(tail_4_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(67.56, -0.52, -22.79));
   if (k == 1) return(xsVectorSet(64.82, -0.73, -21.53));
   if (k == 2) return(xsVectorSet(61.94, -0.69, -20.52));
   if (k == 3) return(xsVectorSet(58.93, -0.18, -20.06));
   if (k == 4) return(xsVectorSet(55.94, 0.34, -20.37));
   if (k == 5) return(xsVectorSet(53.01, 0.73, -21.05));
   if (k == 6) return(xsVectorSet(50.03, 0.80, -21.66));
   if (k == 7) return(xsVectorSet(46.97, 0.41, -21.77));
   if (k == 8) return(xsVectorSet(44.03, 0.04, -21.08));
   if (k == 9) return(xsVectorSet(41.25, -0.16, -19.95));
   if (k == 10) return(xsVectorSet(38.52, -0.13, -18.72));
   if (k == 11) return(xsVectorSet(35.73, 0.44, -17.59));
   if (k == 12) return(xsVectorSet(32.81, 0.96, -16.84));
   if (k == 13) return(xsVectorSet(29.85, 1.02, -15.97));
   if (k == 14) return(xsVectorSet(27.16, 0.89, -14.44));
   if (k == 15) return(xsVectorSet(25.00, 0.13, -12.25));
   if (k == 16) return(xsVectorSet(23.75, -0.84, -9.52));
   if (k == 17) return(xsVectorSet(23.02, -0.99, -6.54));
   if (k == 18) return(xsVectorSet(21.70, -0.99, -3.75));
   if (k == 19) return(xsVectorSet(19.72, -0.99, -1.37));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_1(int k = 0)
{
   if (k == 20) return(xsVectorSet(17.23, -0.99, 0.45));
   if (k == 21) return(xsVectorSet(14.36, -0.99, 1.60));
   if (k == 22) return(xsVectorSet(11.30, -0.73, 2.00));
   if (k == 23) return(xsVectorSet(8.28, -0.02, 1.54));
   if (k == 24) return(xsVectorSet(5.58, 0.30, 0.24));
   if (k == 25) return(xsVectorSet(2.93, 1.50, -1.18));
   if (k == 26) return(xsVectorSet(0.32, 1.34, -3.12));
   if (k == 27) return(xsVectorSet(-2.76, 0.15, -3.71));
   if (k == 28) return(xsVectorSet(-5.20, 0, -2.85));
   if (k == 29) return(xsVectorSet(-6.78, -0.01, -2.18));
   if (k == 30) return(xsVectorSet(-7.40, -0.03, -1.92));
   if (k == 31) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 32) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 33) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 34) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 35) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 36) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 37) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 38) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 39) return(xsVectorSet(-7.50, -0.03, -1.87));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_2(int k = 0)
{
   if (k == 40) return(xsVectorSet(-7.53, -0.04, -1.86));
   if (k == 41) return(xsVectorSet(-7.91, -0.07, -1.70));
   if (k == 42) return(xsVectorSet(-9.10, -0.35, -1.20));
   if (k == 43) return(xsVectorSet(-11.22, -1.71, -0.26));
   if (k == 44) return(xsVectorSet(-13.75, -2.62, 1.64));
   if (k == 45) return(xsVectorSet(-17.54, -2.65, 2.91));
   if (k == 46) return(xsVectorSet(-20.89, -2.21, 0.68));
   if (k == 47) return(xsVectorSet(-20.86, -0.44, -2.93));
   if (k == 48) return(xsVectorSet(-18.35, 0, -4.59));
   if (k == 49) return(xsVectorSet(-15.63, 0, -5.85));
   if (k == 50) return(xsVectorSet(-12.91, -0.06, -7.11));
   if (k == 51) return(xsVectorSet(-10.20, 0.46, -8.41));
   if (k == 52) return(xsVectorSet(-7.35, 0.99, -9.41));
   if (k == 53) return(xsVectorSet(-4.48, 0.70, -10.55));
   if (k == 54) return(xsVectorSet(-2.10, -0.18, -12.45));
   if (k == 55) return(xsVectorSet(-0.43, -0.95, -14.94));
   if (k == 56) return(xsVectorSet(1.07, -0.99, -17.64));
   if (k == 57) return(xsVectorSet(3.15, -0.99, -19.92));
   if (k == 58) return(xsVectorSet(5.74, -0.99, -21.61));
   if (k == 59) return(xsVectorSet(8.66, -0.99, -22.61));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(11.74, -0.93, -22.86));
   if (k == 61) return(xsVectorSet(14.77, -0.38, -22.33));
   if (k == 62) return(xsVectorSet(17.42, 0.67, -20.89));
   if (k == 63) return(xsVectorSet(19.62, 1.01, -18.79));
   if (k == 64) return(xsVectorSet(22.11, 1.01, -16.95));
   if (k == 65) return(xsVectorSet(24.98, 0.81, -15.80));
   if (k == 66) return(xsVectorSet(28.03, 0.42, -15.51));
   if (k == 67) return(xsVectorSet(31.00, 0.23, -16.01));
   if (k == 68) return(xsVectorSet(33.87, 0.05, -16.89));
   if (k == 69) return(xsVectorSet(36.66, -0.22, -18.01));
   if (k == 70) return(xsVectorSet(39.39, -0.69, -19.26));
   if (k == 71) return(xsVectorSet(42.12, -0.80, -20.61));
   if (k == 72) return(xsVectorSet(45.04, -0.54, -21.50));
   if (k == 73) return(xsVectorSet(48.06, -0.03, -21.68));
   if (k == 74) return(xsVectorSet(51.03, 0.50, -21.22));
   if (k == 75) return(xsVectorSet(53.96, 0.78, -20.50));
   if (k == 76) return(xsVectorSet(56.98, 0.62, -20.02));
   if (k == 77) return(xsVectorSet(60.01, 0.36, -20.21));
   if (k == 78) return(xsVectorSet(62.92, 0.12, -20.96));
   if (k == 79) return(xsVectorSet(65.71, -0.09, -22.07));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_4(int k = 0)
{
   if (k == 80) return(xsVectorSet(68.43, -0.26, -23.35));
   if (k == 81) return(xsVectorSet(71.14, -0.35, -24.63));
   if (k == 82) return(xsVectorSet(73.92, -0.32, -25.79));
   if (k == 83) return(xsVectorSet(76.80, -0.24, -26.68));
   if (k == 84) return(xsVectorSet(79.73, -0.10, -27.31));
   if (k == 85) return(xsVectorSet(82.71, 0.05, -27.71));
   if (k == 86) return(xsVectorSet(85.70, -0.09, -27.96));
   if (k == 87) return(xsVectorSet(88.68, -0.16, -28.32));
   if (k == 88) return(xsVectorSet(91.66, 0, -28.64));
   if (k == 89) return(xsVectorSet(94.66, -0.03, -28.77));
   if (k == 90) return(xsVectorSet(97.66, -0.03, -28.92));
   if (k == 91) return(xsVectorSet(100.65, -0.01, -29.04));
   if (k == 92) return(xsVectorSet(103.65, 0, -29.13));
   if (k == 93) return(xsVectorSet(106.65, -0.03, -29.21));
   if (k == 94) return(xsVectorSet(109.65, -0.04, -29.30));
   if (k == 95) return(xsVectorSet(112.65, -0.02, -29.39));
   if (k == 96) return(xsVectorSet(115.65, -0.01, -29.43));
   if (k == 97) return(xsVectorSet(118.65, -0.01, -29.45));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_5(int k = 0)
{
   if (k == 117) return(xsVectorSet(126.64, 0.01, -29.48));
   if (k == 118) return(xsVectorSet(123.64, 0.02, -29.47));
   if (k == 119) return(xsVectorSet(120.64, 0.03, -29.46));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_6(int k = 0)
{
   if (k == 120) return(xsVectorSet(117.64, 0.04, -29.45));
   if (k == 121) return(xsVectorSet(114.64, 0.01, -29.42));
   if (k == 122) return(xsVectorSet(111.64, 0, -29.35));
   if (k == 123) return(xsVectorSet(108.64, 0.02, -29.27));
   if (k == 124) return(xsVectorSet(105.64, 0.04, -29.19));
   if (k == 125) return(xsVectorSet(102.64, 0, -29.11));
   if (k == 126) return(xsVectorSet(99.65, 0.09, -28.98));
   if (k == 127) return(xsVectorSet(96.65, 0.16, -28.90));
   if (k == 128) return(xsVectorSet(93.65, -0.02, -28.79));
   if (k == 129) return(xsVectorSet(90.66, 0.02, -28.46));
   if (k == 130) return(xsVectorSet(87.68, 0.19, -28.18));
   if (k == 131) return(xsVectorSet(84.95, 0.29, -27.99));
   if (k == 132) return(xsVectorSet(82.96, 0.33, -27.81));
   if (k == 133) return(xsVectorSet(82.05, 0.34, -27.70));
   if (k == 134) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 135) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 136) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 137) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 138) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 139) return(xsVectorSet(81.84, 0.35, -27.68));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_7(int k = 0)
{
   if (k == 140) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 141) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 142) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 143) return(xsVectorSet(81.83, 0.35, -27.68));
   if (k == 144) return(xsVectorSet(81.57, 0.35, -27.64));
   if (k == 145) return(xsVectorSet(80.57, 0.35, -27.50));
   if (k == 146) return(xsVectorSet(78.51, 0.31, -27.12));
   if (k == 147) return(xsVectorSet(75.81, 0.16, -26.40));
   if (k == 148) return(xsVectorSet(73.00, -0.03, -25.35));
   if (k == 149) return(xsVectorSet(70.27, -0.26, -24.11));
   if (k == 150) return(xsVectorSet(67.56, -0.52, -22.79));
   if (k == 151) return(xsVectorSet(64.82, -0.73, -21.53));
   if (k == 152) return(xsVectorSet(61.94, -0.69, -20.52));
   if (k == 153) return(xsVectorSet(58.93, -0.18, -20.06));
   if (k == 154) return(xsVectorSet(55.94, 0.34, -20.37));
   if (k == 155) return(xsVectorSet(53.01, 0.73, -21.05));
   if (k == 156) return(xsVectorSet(50.03, 0.80, -21.66));
   if (k == 157) return(xsVectorSet(46.97, 0.41, -21.77));
   if (k == 158) return(xsVectorSet(44.03, 0.04, -21.08));
   if (k == 159) return(xsVectorSet(41.25, -0.16, -19.95));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_8(int k = 0)
{
   if (k == 160) return(xsVectorSet(38.52, -0.13, -18.72));
   if (k == 161) return(xsVectorSet(35.73, 0.44, -17.59));
   if (k == 162) return(xsVectorSet(32.81, 0.96, -16.84));
   if (k == 163) return(xsVectorSet(29.85, 1.02, -15.97));
   if (k == 164) return(xsVectorSet(27.16, 0.89, -14.44));
   if (k == 165) return(xsVectorSet(25.00, 0.13, -12.25));
   if (k == 166) return(xsVectorSet(23.75, -0.84, -9.52));
   if (k == 167) return(xsVectorSet(23.02, -0.99, -6.54));
   if (k == 168) return(xsVectorSet(21.70, -0.99, -3.75));
   if (k == 169) return(xsVectorSet(19.72, -0.99, -1.37));
   if (k == 170) return(xsVectorSet(17.23, -0.99, 0.45));
   if (k == 171) return(xsVectorSet(14.36, -0.99, 1.60));
   if (k == 172) return(xsVectorSet(11.30, -0.73, 2.00));
   if (k == 173) return(xsVectorSet(8.28, -0.02, 1.54));
   if (k == 174) return(xsVectorSet(5.58, 0.30, 0.24));
   if (k == 175) return(xsVectorSet(2.93, 1.50, -1.18));
   if (k == 176) return(xsVectorSet(0.32, 1.34, -3.12));
   if (k == 177) return(xsVectorSet(-2.76, 0.15, -3.71));
   if (k == 178) return(xsVectorSet(-5.20, 0, -2.85));
   if (k == 179) return(xsVectorSet(-6.78, -0.01, -2.18));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_9(int k = 0)
{
   if (k == 180) return(xsVectorSet(-7.40, -0.03, -1.92));
   if (k == 181) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 182) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 183) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 184) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 185) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 186) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 187) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 188) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 189) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 190) return(xsVectorSet(-7.53, -0.04, -1.86));
   if (k == 191) return(xsVectorSet(-7.91, -0.07, -1.70));
   if (k == 192) return(xsVectorSet(-9.10, -0.35, -1.20));
   if (k == 193) return(xsVectorSet(-11.22, -1.71, -0.26));
   if (k == 194) return(xsVectorSet(-13.75, -2.62, 1.64));
   if (k == 195) return(xsVectorSet(-17.54, -2.65, 2.91));
   if (k == 196) return(xsVectorSet(-20.89, -2.21, 0.68));
   if (k == 197) return(xsVectorSet(-20.86, -0.44, -2.93));
   if (k == 198) return(xsVectorSet(-18.35, 0, -4.59));
   if (k == 199) return(xsVectorSet(-15.63, 0, -5.85));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_10(int k = 0)
{
   if (k == 200) return(xsVectorSet(-12.91, -0.06, -7.11));
   if (k == 201) return(xsVectorSet(-10.20, 0.46, -8.41));
   if (k == 202) return(xsVectorSet(-7.35, 0.99, -9.41));
   if (k == 203) return(xsVectorSet(-4.48, 0.70, -10.55));
   if (k == 204) return(xsVectorSet(-2.10, -0.18, -12.45));
   if (k == 205) return(xsVectorSet(-0.43, -0.95, -14.94));
   if (k == 206) return(xsVectorSet(1.07, -0.99, -17.64));
   if (k == 207) return(xsVectorSet(3.15, -0.99, -19.92));
   if (k == 208) return(xsVectorSet(5.74, -0.99, -21.61));
   if (k == 209) return(xsVectorSet(8.66, -0.99, -22.61));
   if (k == 210) return(xsVectorSet(11.74, -0.93, -22.86));
   if (k == 211) return(xsVectorSet(14.77, -0.38, -22.33));
   if (k == 212) return(xsVectorSet(17.42, 0.67, -20.89));
   if (k == 213) return(xsVectorSet(19.62, 1.01, -18.79));
   if (k == 214) return(xsVectorSet(22.11, 1.01, -16.95));
   if (k == 215) return(xsVectorSet(24.98, 0.81, -15.80));
   if (k == 216) return(xsVectorSet(28.03, 0.42, -15.51));
   if (k == 217) return(xsVectorSet(31.00, 0.23, -16.01));
   if (k == 218) return(xsVectorSet(33.87, 0.05, -16.89));
   if (k == 219) return(xsVectorSet(36.66, -0.22, -18.01));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_11(int k = 0)
{
   if (k == 220) return(xsVectorSet(39.39, -0.69, -19.26));
   if (k == 221) return(xsVectorSet(42.12, -0.80, -20.61));
   if (k == 222) return(xsVectorSet(45.04, -0.54, -21.50));
   if (k == 223) return(xsVectorSet(48.06, -0.03, -21.68));
   if (k == 224) return(xsVectorSet(51.03, 0.50, -21.22));
   if (k == 225) return(xsVectorSet(53.96, 0.78, -20.50));
   if (k == 226) return(xsVectorSet(56.98, 0.62, -20.02));
   if (k == 227) return(xsVectorSet(60.01, 0.36, -20.21));
   if (k == 228) return(xsVectorSet(62.92, 0.12, -20.96));
   if (k == 229) return(xsVectorSet(65.71, -0.09, -22.07));
   if (k == 230) return(xsVectorSet(68.43, -0.26, -23.35));
   if (k == 231) return(xsVectorSet(71.14, -0.35, -24.63));
   if (k == 232) return(xsVectorSet(73.92, -0.32, -25.79));
   if (k == 233) return(xsVectorSet(76.80, -0.24, -26.68));
   if (k == 234) return(xsVectorSet(79.73, -0.10, -27.31));
   if (k == 235) return(xsVectorSet(82.71, 0.05, -27.71));
   if (k == 236) return(xsVectorSet(85.70, -0.09, -27.96));
   if (k == 237) return(xsVectorSet(88.68, -0.16, -28.32));
   if (k == 238) return(xsVectorSet(91.66, 0, -28.64));
   if (k == 239) return(xsVectorSet(94.66, -0.03, -28.77));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_12(int k = 0)
{
   if (k == 240) return(xsVectorSet(97.66, -0.03, -28.92));
   if (k == 241) return(xsVectorSet(100.65, -0.01, -29.04));
   if (k == 242) return(xsVectorSet(103.65, 0, -29.13));
   if (k == 243) return(xsVectorSet(106.65, -0.03, -29.21));
   if (k == 244) return(xsVectorSet(109.65, -0.04, -29.30));
   if (k == 245) return(xsVectorSet(112.65, -0.02, -29.39));
   if (k == 246) return(xsVectorSet(115.65, -0.01, -29.43));
   if (k == 247) return(xsVectorSet(118.65, -0.01, -29.45));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_13(int k = 0)
{
   if (k == 267) return(xsVectorSet(126.64, 0.01, -29.48));
   if (k == 268) return(xsVectorSet(123.64, 0.02, -29.47));
   if (k == 269) return(xsVectorSet(120.64, 0.03, -29.46));
   if (k == 270) return(xsVectorSet(117.64, 0.04, -29.45));
   if (k == 271) return(xsVectorSet(114.64, 0.01, -29.42));
   if (k == 272) return(xsVectorSet(111.64, 0, -29.35));
   if (k == 273) return(xsVectorSet(108.64, 0.02, -29.27));
   if (k == 274) return(xsVectorSet(105.64, 0.04, -29.19));
   if (k == 275) return(xsVectorSet(102.64, 0, -29.11));
   if (k == 276) return(xsVectorSet(99.65, 0.09, -28.98));
   if (k == 277) return(xsVectorSet(96.65, 0.16, -28.90));
   if (k == 278) return(xsVectorSet(93.65, -0.02, -28.79));
   if (k == 279) return(xsVectorSet(90.66, 0.02, -28.46));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(87.68, 0.19, -28.18));
   if (k == 281) return(xsVectorSet(84.95, 0.29, -27.99));
   if (k == 282) return(xsVectorSet(82.96, 0.33, -27.81));
   if (k == 283) return(xsVectorSet(82.05, 0.34, -27.70));
   if (k == 284) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 285) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 286) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 287) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 288) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 289) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 290) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 291) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 292) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 293) return(xsVectorSet(81.83, 0.35, -27.68));
   if (k == 294) return(xsVectorSet(81.57, 0.35, -27.64));
   if (k == 295) return(xsVectorSet(80.57, 0.35, -27.50));
   if (k == 296) return(xsVectorSet(78.51, 0.31, -27.12));
   if (k == 297) return(xsVectorSet(75.81, 0.16, -26.40));
   if (k == 298) return(xsVectorSet(73.00, -0.03, -25.35));
   if (k == 299) return(xsVectorSet(70.27, -0.26, -24.11));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5(int k = 0)
{
   if (k < 20) return(tail_5_0(k));
   if (k < 40) return(tail_5_1(k));
   if (k < 60) return(tail_5_2(k));
   if (k < 80) return(tail_5_3(k));
   if (k < 100) return(tail_5_4(k));
   if (k < 120) return(tail_5_5(k));
   if (k < 140) return(tail_5_6(k));
   if (k < 160) return(tail_5_7(k));
   if (k < 180) return(tail_5_8(k));
   if (k < 200) return(tail_5_9(k));
   if (k < 220) return(tail_5_10(k));
   if (k < 240) return(tail_5_11(k));
   if (k < 260) return(tail_5_12(k));
   if (k < 280) return(tail_5_13(k));
   if (k < 300) return(tail_5_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail(int v = 0, int k = 0)
{
   if (v == 1) return(tail_1(k));
   if (v == 3) return(tail_3(k));
   if (v == 4) return(tail_4(k));
   if (v == 5) return(tail_5(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}

void stand(int u = 0, bool on = false)        // a vehicle in the city, or away from it while it is locked. It keeps its clip: to hide it and
{                                             // show it would begin the clip again, and the vehicle would jump when the next one came
   if (on) hcUnitTeleportToWPID(getUnit(u), gHere);
   else hcUnitTeleportToWPID(getUnit(u), gAway);
}
void play(int v = 0, int k = 0)              // every unit of a vehicle starts a clip, and its keeper starts to wait
{
   int u = 0;
   for (u = 0; < 7)
   {
      if (vehicleOf(u) == v) hcUnitPlayAnim(getUnit(u), what(k), 600.0, 1, false);
   }
   setStep(v, k);
   setBusy(v, 0);
   gNow = begins(k);
   if (lasts(k) > 0.0) hcUnitWait(getKeeper(v), lasts(k), false);
}
rule streets active highFrequency
{
   if (getRound(5) < 0) return;
   int v = 0;
   int now = 0;
   for (v = 0; < 6)
   {
      if (runs(v))
      {
         now = hcUnitGetActionType(getRound(v));
         if (now == cWaits) setTurning(v, 1);
         if (now != cWaits)
         {
            if (getTurning(v) == 1)
            {
               setTurning(v, 0);
               hcUnitWait(getRound(v), 300.0, false);
               play(v, loopOf(v));
            }
         }
         now = hcUnitGetActionType(getKeeper(v));
         if (now == cWaits) setBusy(v, 1);
         if (now != cWaits)
         {
            if (getBusy(v) == 1) play(v, getStep(v) + 1);
         }
      }
   }
}
float gNear = 0.0;                            // what near() found: how far, the nearest point, and the way the vehicle goes there
vector gPoint = cInvalidVector;
vector gWay = cInvalidVector;
void near(vector at = cInvalidVector, vector a = cInvalidVector, vector b = cInvalidVector)
{
   vector d = b - a;
   vector e = at - a;
   float dx = xsVectorGetX(d);
   float dz = xsVectorGetZ(d);
   float l = dx * dx + dz * dz;
   if (l < 0.0001) return;
   float f = (xsVectorGetX(e) * dx + xsVectorGetZ(e) * dz) / l;
   if (f < 0.0) f = 0.0;
   if (f > 1.0) f = 1.0;
   float px = xsVectorGetX(a) + dx * f;
   float pz = xsVectorGetZ(a) + dz * f;
   vector p = xsVectorSet(px, 0.0, pz);
   float r = xsVectorLength(xsVectorSet(xsVectorGetX(at) - px, 0.0, xsVectorGetZ(at) - pz));
   if (r < gNear)
   {
      gNear = r;
      gPoint = p;
      gWay = xsVectorNormalize(xsVectorSet(dx, 0.0, dz));
   }
}
//   People. Four times a second, for one vehicle a frame, each walker's next seconds are compared with where the vehicle will be at the same
//   moment. Nothing on the way: nothing is done. Else they do the first of these that is safe: wait on the pavement before the street, and
//   then go on; go across, faster if need be; go to the nearest pavement and wait there; step out of the way.
//   pavedRow, groundRow: the pavement and all the ground people walk on, in cells of a metre, twenty-nine to a number (a constant has nine digits at most).
int pavedRow_1(int i = 0)
{
   if (i == 28) return(25165824);
   if (i == 36) return(50331648);
   if (i == 39) return(448);
   return(0);
}
int pavedRow_2(int i = 0)
{
   if (i == 44) return(50331648);
   if (i == 47) return(1008);
   if (i == 52) return(33554432);
   if (i == 55) return(252);
   return(0);
}
int pavedRow_3(int i = 0)
{
   if (i == 60) return(33554432);
   if (i == 63) return(31);
   if (i == 68) return(67108864);
   if (i == 70) return(268435456);
   if (i == 71) return(7);
   if (i == 78) return(520093696);
   if (i == 79) return(1);
   return(0);
}
int pavedRow_4(int i = 0)
{
   if (i == 84) return(256);
   if (i == 86) return(260046848);
   if (i == 94) return(66060288);
   return(0);
}
int pavedRow_5(int i = 0)
{
   if (i == 101) return(2097024);
   if (i == 102) return(16515072);
   if (i == 109) return(16770032);
   if (i == 110) return(1966080);
   if (i == 117) return(66584605);
   if (i == 118) return(516096);
   return(0);
}
int pavedRow_6(int i = 0)
{
   if (i == 125) return(260046848);
   if (i == 126) return(129024);
   if (i == 132) return(131072);
   if (i == 133) return(520093696);
   if (i == 134) return(31744);
   return(0);
}
int pavedRow_7(int i = 0)
{
   if (i == 140) return(65536);
   if (i == 141) return(469762048);
   if (i == 142) return(8065);
   if (i == 148) return(65536);
   if (i == 149) return(402653184);
   if (i == 150) return(995);
   if (i == 156) return(49152);
   if (i == 158) return(247);
   if (i == 159) return(65536);
   return(0);
}
int pavedRow_8(int i = 0)
{
   if (i == 164) return(49152);
   if (i == 165) return(4088);
   if (i == 166) return(62);
   if (i == 167) return(98304);
   if (i == 172) return(16384);
   if (i == 173) return(32766);
   if (i == 174) return(14);
   if (i == 175) return(245760);
   return(0);
}
int pavedRow_9(int i = 0)
{
   if (i == 180) return(268435456);
   if (i == 181) return(131071);
   if (i == 183) return(258048);
   if (i == 188) return(402657280);
   if (i == 189) return(262143);
   if (i == 191) return(126976);
   if (i == 196) return(503323648);
   if (i == 197) return(523839);
   if (i == 199) return(29184);
   return(0);
}
int pavedRow_10(int i = 0)
{
   if (i == 204) return(520100864);
   if (i == 205) return(1040391);
   if (i == 207) return(210944);
   if (i == 212) return(520099840);
   if (i == 213) return(2064385);
   if (i == 215) return(101440);
   return(0);
}
int pavedRow_11(int i = 0)
{
   if (i == 220) return(528487168);
   if (i == 221) return(4128768);
   if (i == 223) return(116224);
   if (i == 228) return(264249088);
   if (i == 229) return(4063232);
   if (i == 231) return(123776);
   if (i == 236) return(130024320);
   if (i == 237) return(8126464);
   if (i == 239) return(63716);
   return(0);
}
int pavedRow_12(int i = 0)
{
   if (i == 244) return(65012608);
   if (i == 245) return(7864320);
   if (i == 247) return(64762);
   if (i == 252) return(65012160);
   if (i == 253) return(16252928);
   if (i == 255) return(7420);
   return(0);
}
int pavedRow_13(int i = 0)
{
   if (i == 260) return(32506360);
   if (i == 261) return(16252928);
   if (i == 263) return(15868);
   if (i == 267) return(3145728);
   if (i == 268) return(32506104);
   if (i == 269) return(15728640);
   if (i == 270) return(33554432);
   if (i == 271) return(14822);
   if (i == 275) return(3670016);
   if (i == 276) return(15728696);
   if (i == 277) return(32505856);
   if (i == 278) return(452984832);
   if (i == 279) return(13249);
   return(0);
}
int pavedRow_14(int i = 0)
{
   if (i == 283) return(3670016);
   if (i == 284) return(15728696);
   if (i == 285) return(32505856);
   if (i == 286) return(528482304);
   if (i == 287) return(1996);
   if (i == 291) return(3145728);
   if (i == 292) return(15728672);
   if (i == 293) return(32505856);
   if (i == 294) return(132120576);
   if (i == 295) return(8094);
   if (i == 299) return(3145728);
   return(0);
}
int pavedRow_15(int i = 0)
{
   if (i == 300) return(15728672);
   if (i == 301) return(32505856);
   if (i == 302) return(334495744);
   if (i == 303) return(3903);
   if (i == 307) return(2097152);
   if (i == 308) return(15728640);
   if (i == 309) return(32505856);
   if (i == 310) return(284950528);
   if (i == 311) return(1663);
   if (i == 316) return(32505856);
   if (i == 317) return(15728640);
   if (i == 318) return(478019584);
   if (i == 319) return(1011);
   return(0);
}
int pavedRow_16(int i = 0)
{
   if (i == 323) return(528482304);
   if (i == 324) return(32505871);
   if (i == 325) return(15728640);
   if (i == 326) return(520519680);
   if (i == 327) return(499);
   if (i == 331) return(503316480);
   if (i == 332) return(31457287);
   if (i == 333) return(16252928);
   if (i == 334) return(528990208);
   if (i == 335) return(127);
   return(0);
}
int pavedRow_17(int i = 0)
{
   if (i == 340) return(65011712);
   if (i == 341) return(16252928);
   if (i == 342) return(468180992);
   if (i == 343) return(31);
   if (i == 348) return(65011712);
   if (i == 349) return(8126464);
   if (i == 350) return(435173376);
   if (i == 351) return(15);
   if (i == 356) return(130023424);
   if (i == 357) return(8257536);
   if (i == 358) return(536353792);
   if (i == 359) return(15);
   return(0);
}
int pavedRow_18(int i = 0)
{
   if (i == 361) return(786432);
   if (i == 364) return(264241152);
   if (i == 365) return(4128768);
   if (i == 366) return(536747776);
   if (i == 367) return(7);
   if (i == 369) return(1966080);
   if (i == 372) return(528482304);
   if (i == 373) return(4161536);
   if (i == 374) return(536813440);
   if (i == 375) return(3);
   if (i == 377) return(16646144);
   return(0);
}
int pavedRow_19(int i = 0)
{
   if (i == 380) return(520093696);
   if (i == 381) return(2080771);
   if (i == 382) return(533712768);
   if (i == 383) return(1);
   if (i == 385) return(536215552);
   if (i == 388) return(503316480);
   if (i == 389) return(1044495);
   if (i == 390) return(535814912);
   if (i == 393) return(534970368);
   if (i == 394) return(3);
   if (i == 396) return(469762048);
   if (i == 397) return(524287);
   if (i == 398) return(268431552);
   return(0);
}
int pavedRow_20(int i = 0)
{
   if (i == 401) return(196608);
   if (i == 404) return(402653184);
   if (i == 405) return(262143);
   if (i == 406) return(134200418);
   if (i == 408) return(31457280);
   if (i == 409) return(65536);
   if (i == 413) return(65535);
   if (i == 414) return(67059577);
   if (i == 416) return(31457280);
   if (i == 417) return(65536);
   return(0);
}
int pavedRow_21(int i = 0)
{
   if (i == 420) return(1656);
   if (i == 421) return(134234108);
   if (i == 422) return(16760588);
   if (i == 424) return(58720320);
   if (i == 425) return(32771);
   if (i == 428) return(1564);
   if (i == 429) return(992);
   if (i == 430) return(8388559);
   if (i == 432) return(528482400);
   if (i == 433) return(32775);
   if (i == 436) return(6);
   if (i == 437) return(285212672);
   if (i == 438) return(2096615);
   return(0);
}
int pavedRow_22(int i = 0)
{
   if (i == 440) return(532676704);
   if (i == 441) return(16447);
   if (i == 444) return(3);
   if (i == 445) return(411041792);
   if (i == 446) return(522727);
   if (i == 448) return(532676704);
   if (i == 449) return(16639);
   if (i == 451) return(268435456);
   if (i == 452) return(3);
   if (i == 453) return(503316480);
   if (i == 454) return(131055);
   if (i == 456) return(532676640);
   if (i == 457) return(9215);
   if (i == 458) return(65536);
   if (i == 459) return(268435456);
   return(0);
}
int pavedRow_23(int i = 0)
{
   if (i == 460) return(16387);
   if (i == 461) return(51380224);
   if (i == 462) return(32719);
   if (i == 464) return(534773760);
   if (i == 465) return(3999);
   if (i == 466) return(98304);
   if (i == 467) return(469762048);
   if (i == 468) return(57345);
   if (i == 469) return(26738688);
   if (i == 470) return(16286);
   if (i == 472) return(535822720);
   if (i == 473) return(31);
   if (i == 474) return(24576);
   if (i == 475) return(503316480);
   if (i == 476) return(122880);
   if (i == 477) return(209584128);
   if (i == 478) return(3902);
   return(0);
}
int pavedRow_24(int i = 0)
{
   if (i == 480) return(536348416);
   if (i == 481) return(3);
   if (i == 482) return(12288);
   if (i == 483) return(251658240);
   if (i == 484) return(122880);
   if (i == 485) return(507445248);
   if (i == 486) return(1020);
   if (i == 488) return(66862848);
   if (i == 490) return(4096);
   if (i == 491) return(130023424);
   if (i == 492) return(360448);
   if (i == 493) return(530513920);
   if (i == 494) return(505);
   if (i == 496) return(1974272);
   if (i == 498) return(4096);
   if (i == 499) return(65011712);
   return(0);
}
int pavedRow_25(int i = 0)
{
   if (i == 500) return(983040);
   if (i == 501) return(398852096);
   if (i == 502) return(251);
   if (i == 506) return(4096);
   if (i == 507) return(32505856);
   if (i == 508) return(1966080);
   if (i == 509) return(334495744);
   if (i == 510) return(63);
   if (i == 514) return(4096);
   if (i == 515) return(16252928);
   if (i == 516) return(4063232);
   if (i == 517) return(536346624);
   if (i == 518) return(31);
   return(0);
}
int pavedRow_26(int i = 0)
{
   if (i == 522) return(268435456);
   if (i == 523) return(8126464);
   if (i == 524) return(410779648);
   if (i == 525) return(536608768);
   if (i == 526) return(7);
   if (i == 530) return(402653184);
   if (i == 531) return(1835009);
   if (i == 532) return(486014976);
   if (i == 533) return(530317312);
   if (i == 534) return(3);
   if (i == 538) return(402657280);
   if (i == 539) return(983041);
   return(0);
}
int pavedRow_27(int i = 0)
{
   if (i == 540) return(82837504);
   if (i == 541) return(530317312);
   if (i == 542) return(1);
   if (i == 546) return(268464128);
   if (i == 547) return(491527);
   if (i == 548) return(232783872);
   if (i == 549) return(536346624);
   if (i == 550) return(1);
   if (i == 554) return(28672);
   if (i == 555) return(245775);
   if (i == 556) return(130023424);
   if (i == 557) return(536346624);
   if (i == 558) return(1);
   return(0);
}
int pavedRow_28(int i = 0)
{
   if (i == 563) return(61470);
   if (i == 564) return(125829120);
   if (i == 565) return(536346624);
   if (i == 566) return(3);
   if (i == 568) return(511703520);
   if (i == 569) return(335531776);
   if (i == 570) return(7);
   if (i == 571) return(57404);
   if (i == 572) return(251658240);
   if (i == 573) return(536346624);
   if (i == 574) return(1);
   if (i == 576) return(536870880);
   if (i == 577) return(536870656);
   if (i == 578) return(7);
   if (i == 579) return(24696);
   return(0);
}
int pavedRow_29(int i = 0)
{
   if (i == 580) return(503316480);
   if (i == 581) return(267386880);
   if (i == 584) return(536870904);
   if (i == 585) return(536870851);
   if (i == 586) return(31);
   if (i == 587) return(240);
   if (i == 588) return(503316480);
   if (i == 589) return(133169153);
   if (i == 592) return(534781944);
   if (i == 593) return(65475);
   if (i == 594) return(28);
   if (i == 597) return(267386883);
   return(0);
}
int pavedRow_30(int i = 0)
{
   if (i == 600) return(24);
   if (i == 601) return(195);
   if (i == 602) return(28);
   if (i == 605) return(535822336);
   if (i == 608) return(31);
   if (i == 609) return(255);
   if (i == 613) return(535822336);
   if (i == 616) return(31);
   if (i == 617) return(255);
   return(0);
}
int pavedRow_31(int i = 0)
{
   if (i == 621) return(534773760);
   if (i == 622) return(1);
   if (i == 624) return(31);
   if (i == 625) return(255);
   if (i == 629) return(534773760);
   if (i == 630) return(1);
   if (i == 632) return(31);
   if (i == 633) return(255);
   if (i == 637) return(534773760);
   if (i == 638) return(3);
   return(0);
}
int pavedRow_32(int i = 0)
{
   if (i == 640) return(3);
   if (i == 641) return(255);
   if (i == 645) return(534773760);
   if (i == 646) return(7);
   if (i == 649) return(255);
   if (i == 653) return(534773760);
   if (i == 654) return(15);
   if (i == 657) return(255);
   return(0);
}
int pavedRow_33(int i = 0)
{
   if (i == 661) return(532676608);
   if (i == 662) return(63);
   if (i == 665) return(255);
   if (i == 669) return(532676608);
   if (i == 670) return(63);
   if (i == 673) return(255);
   if (i == 677) return(331350016);
   if (i == 678) return(127);
   return(0);
}
int pavedRow_34(int i = 0)
{
   if (i == 681) return(255);
   if (i == 685) return(297795584);
   if (i == 686) return(127);
   if (i == 693) return(8388608);
   if (i == 694) return(127);
   return(0);
}
int pavedRow_35(int i = 0)
{
   if (i == 702) return(126);
   if (i == 710) return(254);
   if (i == 718) return(240);
   return(0);
}
int pavedRow_36(int i = 0)
{
   if (i == 726) return(240);
   if (i == 732) return(134217728);
   if (i == 734) return(224);
   return(0);
}
int pavedRow_37(int i = 0)
{
   if (i == 740) return(134217728);
   if (i == 742) return(192);
   if (i == 750) return(448);
   if (i == 758) return(384);
   return(0);
}
int pavedRow_38(int i = 0)
{
   if (i == 765) return(112);
   if (i == 766) return(256);
   if (i == 773) return(509);
   return(0);
}
int pavedRow_39(int i = 0)
{
   if (i == 781) return(1022);
   if (i == 782) return(4096);
   if (i == 789) return(2046);
   if (i == 790) return(64512);
   if (i == 797) return(1932);
   if (i == 798) return(129024);
   return(0);
}
int pavedRow_40(int i = 0)
{
   if (i == 805) return(1796);
   if (i == 806) return(258048);
   if (i == 813) return(1796);
   if (i == 814) return(520192);
   return(0);
}
int pavedRow_41(int i = 0)
{
   if (i == 821) return(1932);
   if (i == 822) return(1040384);
   if (i == 829) return(2012);
   if (i == 830) return(1032192);
   if (i == 837) return(1020);
   if (i == 838) return(2080768);
   return(0);
}
int pavedRow_42(int i = 0)
{
   if (i == 845) return(508);
   if (i == 846) return(2064384);
   if (i == 853) return(504);
   if (i == 854) return(2031616);
   return(0);
}
int pavedRow_43(int i = 0)
{
   if (i == 861) return(1008);
   if (i == 862) return(4128768);
   if (i == 869) return(1792);
   if (i == 870) return(4063232);
   if (i == 877) return(3840);
   if (i == 878) return(16515072);
   return(0);
}
int pavedRow_44(int i = 0)
{
   if (i == 885) return(8064);
   if (i == 886) return(16515072);
   if (i == 887) return(32);
   if (i == 893) return(7936);
   if (i == 894) return(33030144);
   if (i == 895) return(56);
   return(0);
}
int pavedRow_45(int i = 0)
{
   if (i == 901) return(7680);
   if (i == 902) return(32505856);
   if (i == 903) return(60);
   if (i == 909) return(15360);
   if (i == 910) return(66060288);
   if (i == 911) return(63);
   if (i == 917) return(63488);
   if (i == 918) return(534773760);
   if (i == 919) return(63);
   return(0);
}
int pavedRow_46(int i = 0)
{
   if (i == 925) return(120832);
   if (i == 926) return(532676608);
   if (i == 927) return(31);
   if (i == 933) return(229376);
   if (i == 934) return(528482304);
   if (i == 935) return(15);
   return(0);
}
int pavedRow_47(int i = 0)
{
   if (i == 941) return(507904);
   if (i == 942) return(528482304);
   if (i == 943) return(3);
   if (i == 949) return(1032192);
   if (i == 950) return(520108032);
   if (i == 951) return(1);
   if (i == 957) return(1884160);
   if (i == 958) return(503347200);
   return(0);
}
int pavedRow_48(int i = 0)
{
   if (i == 965) return(1835008);
   if (i == 966) return(67140608);
   if (i == 973) return(3932160);
   if (i == 974) return(31744);
   return(0);
}
int pavedRow_49(int i = 0)
{
   if (i == 981) return(8257536);
   if (i == 982) return(15872);
   if (i == 989) return(16646144);
   if (i == 990) return(7936);
   if (i == 997) return(33292288);
   if (i == 998) return(7936);
   return(0);
}
int pavedRow_50(int i = 0)
{
   if (i == 1005) return(66584576);
   if (i == 1006) return(3968);
   if (i == 1013) return(124780544);
   if (i == 1014) return(1984);
   return(0);
}
int pavedRow_51(int i = 0)
{
   if (i == 1021) return(106954752);
   if (i == 1022) return(960);
   if (i == 1029) return(251658240);
   if (i == 1030) return(480);
   if (i == 1037) return(528482304);
   if (i == 1038) return(224);
   return(0);
}
int pavedRow_52(int i = 0)
{
   if (i == 1045) return(528482304);
   if (i == 1046) return(113);
   if (i == 1053) return(318767104);
   if (i == 1054) return(59);
   return(0);
}
int pavedRow_53(int i = 0)
{
   if (i == 1061) return(268435456);
   if (i == 1062) return(63);
   if (i == 1069) return(520093696);
   if (i == 1070) return(31);
   if (i == 1077) return(528482304);
   if (i == 1078) return(15);
   return(0);
}
int pavedRow_54(int i = 0)
{
   if (i == 1085) return(251658240);
   if (i == 1086) return(15);
   return(0);
}
int pavedRow__0(int i = 0)
{
   if (i < 20) return(0);
   if (i < 40) return(pavedRow_1(i));
   if (i < 60) return(pavedRow_2(i));
   if (i < 80) return(pavedRow_3(i));
   if (i < 100) return(pavedRow_4(i));
   if (i < 120) return(pavedRow_5(i));
   if (i < 140) return(pavedRow_6(i));
   if (i < 160) return(pavedRow_7(i));
   if (i < 180) return(pavedRow_8(i));
   if (i < 200) return(pavedRow_9(i));
   return(0);
}
int pavedRow__1(int i = 0)
{
   if (i < 220) return(pavedRow_10(i));
   if (i < 240) return(pavedRow_11(i));
   if (i < 260) return(pavedRow_12(i));
   if (i < 280) return(pavedRow_13(i));
   if (i < 300) return(pavedRow_14(i));
   if (i < 320) return(pavedRow_15(i));
   if (i < 340) return(pavedRow_16(i));
   if (i < 360) return(pavedRow_17(i));
   if (i < 380) return(pavedRow_18(i));
   if (i < 400) return(pavedRow_19(i));
   return(0);
}
int pavedRow__2(int i = 0)
{
   if (i < 420) return(pavedRow_20(i));
   if (i < 440) return(pavedRow_21(i));
   if (i < 460) return(pavedRow_22(i));
   if (i < 480) return(pavedRow_23(i));
   if (i < 500) return(pavedRow_24(i));
   if (i < 520) return(pavedRow_25(i));
   if (i < 540) return(pavedRow_26(i));
   if (i < 560) return(pavedRow_27(i));
   if (i < 580) return(pavedRow_28(i));
   if (i < 600) return(pavedRow_29(i));
   return(0);
}
int pavedRow__3(int i = 0)
{
   if (i < 620) return(pavedRow_30(i));
   if (i < 640) return(pavedRow_31(i));
   if (i < 660) return(pavedRow_32(i));
   if (i < 680) return(pavedRow_33(i));
   if (i < 700) return(pavedRow_34(i));
   if (i < 720) return(pavedRow_35(i));
   if (i < 740) return(pavedRow_36(i));
   if (i < 760) return(pavedRow_37(i));
   if (i < 780) return(pavedRow_38(i));
   if (i < 800) return(pavedRow_39(i));
   return(0);
}
int pavedRow__4(int i = 0)
{
   if (i < 820) return(pavedRow_40(i));
   if (i < 840) return(pavedRow_41(i));
   if (i < 860) return(pavedRow_42(i));
   if (i < 880) return(pavedRow_43(i));
   if (i < 900) return(pavedRow_44(i));
   if (i < 920) return(pavedRow_45(i));
   if (i < 940) return(pavedRow_46(i));
   if (i < 960) return(pavedRow_47(i));
   if (i < 980) return(pavedRow_48(i));
   if (i < 1000) return(pavedRow_49(i));
   return(0);
}
int pavedRow__5(int i = 0)
{
   if (i < 1020) return(pavedRow_50(i));
   if (i < 1040) return(pavedRow_51(i));
   if (i < 1060) return(pavedRow_52(i));
   if (i < 1080) return(pavedRow_53(i));
   if (i < 1100) return(pavedRow_54(i));
   if (i < 1120) return(0);
   if (i < 1140) return(0);
   if (i < 1160) return(0);
   if (i < 1180) return(0);
   if (i < 1200) return(0);
   return(0);
}
int pavedRow(int i = 0)
{
   if (i < 200) return(pavedRow__0(i));
   if (i < 400) return(pavedRow__1(i));
   if (i < 600) return(pavedRow__2(i));
   if (i < 800) return(pavedRow__3(i));
   if (i < 1000) return(pavedRow__4(i));
   if (i < 1200) return(pavedRow__5(i));
   return(0);
}
int groundRow_0(int i = 0)
{
   if (i == 5) return(2);
   if (i == 12) return(402653184);
   if (i == 13) return(7);
   return(0);
}
int groundRow_1(int i = 0)
{
   if (i == 20) return(503316480);
   if (i == 21) return(7);
   if (i == 28) return(528482304);
   if (i == 29) return(15);
   if (i == 36) return(535822336);
   if (i == 37) return(15);
   if (i == 39) return(448);
   return(0);
}
int groundRow_2(int i = 0)
{
   if (i == 44) return(536608768);
   if (i == 45) return(31);
   if (i == 47) return(1008);
   if (i == 52) return(536838144);
   if (i == 53) return(31);
   if (i == 55) return(4092);
   return(0);
}
int groundRow_3(int i = 0)
{
   if (i == 60) return(536862720);
   if (i == 61) return(31);
   if (i == 63) return(4095);
   if (i == 68) return(536862720);
   if (i == 69) return(63);
   if (i == 70) return(268435456);
   if (i == 71) return(8191);
   if (i == 76) return(536862720);
   if (i == 77) return(63);
   if (i == 78) return(520093696);
   if (i == 79) return(8191);
   return(0);
}
int groundRow_4(int i = 0)
{
   if (i == 84) return(536838400);
   if (i == 85) return(3);
   if (i == 86) return(528482304);
   if (i == 87) return(16383);
   if (i == 92) return(536805376);
   if (i == 94) return(535822336);
   if (i == 95) return(16383);
   return(0);
}
int groundRow_5(int i = 0)
{
   if (i == 100) return(536739840);
   if (i == 101) return(2097024);
   if (i == 102) return(536608768);
   if (i == 103) return(16383);
   if (i == 108) return(536608768);
   if (i == 109) return(16777200);
   if (i == 110) return(536739840);
   if (i == 111) return(16383);
   if (i == 116) return(536346624);
   if (i == 117) return(67108863);
   if (i == 118) return(536862720);
   if (i == 119) return(16383);
   return(0);
}
int groundRow_6(int i = 0)
{
   if (i == 124) return(536608768);
   if (i == 125) return(268435455);
   if (i == 126) return(536868864);
   if (i == 127) return(32767);
   if (i == 132) return(536739840);
   if (i == 133) return(536870911);
   if (i == 134) return(536869888);
   if (i == 135) return(65535);
   return(0);
}
int groundRow_7(int i = 0)
{
   if (i == 140) return(536805376);
   if (i == 141) return(536870911);
   if (i == 142) return(536870785);
   if (i == 143) return(65535);
   if (i == 148) return(536805376);
   if (i == 149) return(536870911);
   if (i == 150) return(536870883);
   if (i == 151) return(131071);
   if (i == 156) return(536854528);
   if (i == 157) return(536870911);
   if (i == 158) return(536870903);
   if (i == 159) return(131071);
   return(0);
}
int groundRow_8(int i = 0)
{
   if (i == 164) return(536854528);
   if (i == 165) return(536870911);
   if (i == 166) return(536870911);
   if (i == 167) return(131071);
   if (i == 172) return(536854528);
   if (i == 173) return(536870911);
   if (i == 174) return(536870911);
   if (i == 175) return(262143);
   return(0);
}
int groundRow_9(int i = 0)
{
   if (i == 180) return(536838144);
   if (i == 181) return(536870911);
   if (i == 182) return(536870911);
   if (i == 183) return(262143);
   if (i == 188) return(536842240);
   if (i == 189) return(536870911);
   if (i == 190) return(536870911);
   if (i == 191) return(127999);
   if (i == 196) return(536869888);
   if (i == 197) return(536870463);
   if (i == 198) return(536870911);
   if (i == 199) return(29695);
   return(0);
}
int groundRow_10(int i = 0)
{
   if (i == 204) return(536869888);
   if (i == 205) return(536862727);
   if (i == 206) return(536870911);
   if (i == 207) return(211199);
   if (i == 212) return(536868864);
   if (i == 213) return(536838145);
   if (i == 214) return(536870911);
   if (i == 215) return(101503);
   return(0);
}
int groundRow_11(int i = 0)
{
   if (i == 220) return(536867584);
   if (i == 221) return(536805376);
   if (i == 222) return(536870911);
   if (i == 223) return(116255);
   if (i == 228) return(268435200);
   if (i == 229) return(536739840);
   if (i == 230) return(536870911);
   if (i == 231) return(123791);
   if (i == 236) return(134217600);
   if (i == 237) return(536608768);
   if (i == 238) return(536870911);
   if (i == 239) return(63719);
   return(0);
}
int groundRow_12(int i = 0)
{
   if (i == 244) return(67108736);
   if (i == 245) return(536346624);
   if (i == 246) return(536870911);
   if (i == 247) return(64763);
   if (i == 252) return(67108800);
   if (i == 253) return(536346624);
   if (i == 254) return(134217727);
   if (i == 255) return(7420);
   return(0);
}
int groundRow_13(int i = 0)
{
   if (i == 260) return(33554424);
   if (i == 261) return(536346624);
   if (i == 262) return(134217727);
   if (i == 263) return(15868);
   if (i == 267) return(3670016);
   if (i == 268) return(33554424);
   if (i == 269) return(535822336);
   if (i == 270) return(67108863);
   if (i == 271) return(14822);
   if (i == 275) return(4128768);
   if (i == 276) return(16777144);
   if (i == 277) return(535822336);
   if (i == 278) return(469762047);
   if (i == 279) return(13249);
   return(0);
}
int groundRow_14(int i = 0)
{
   if (i == 283) return(4128768);
   if (i == 284) return(16777016);
   if (i == 285) return(535822336);
   if (i == 286) return(536870911);
   if (i == 287) return(1996);
   if (i == 291) return(4161536);
   if (i == 292) return(16777184);
   if (i == 293) return(535822336);
   if (i == 294) return(134217727);
   if (i == 295) return(8094);
   if (i == 299) return(4177920);
   return(0);
}
int groundRow_15(int i = 0)
{
   if (i == 300) return(16777184);
   if (i == 301) return(535822336);
   if (i == 302) return(335544319);
   if (i == 303) return(3903);
   if (i == 307) return(4177920);
   if (i == 308) return(16777184);
   if (i == 309) return(535822336);
   if (i == 310) return(285212671);
   if (i == 311) return(1663);
   if (i == 315) return(4186112);
   if (i == 316) return(33554416);
   if (i == 317) return(535822336);
   if (i == 318) return(478085119);
   if (i == 319) return(1011);
   return(0);
}
int groundRow_16(int i = 0)
{
   if (i == 323) return(536862720);
   if (i == 324) return(33554431);
   if (i == 325) return(535822336);
   if (i == 326) return(520552447);
   if (i == 327) return(499);
   if (i == 331) return(536862720);
   if (i == 332) return(33554431);
   if (i == 333) return(536346624);
   if (i == 334) return(529006591);
   if (i == 335) return(127);
   if (i == 339) return(536866816);
   return(0);
}
int groundRow_17(int i = 0)
{
   if (i == 340) return(67108863);
   if (i == 341) return(536346624);
   if (i == 342) return(468189183);
   if (i == 343) return(31);
   if (i == 347) return(536870400);
   if (i == 348) return(67108863);
   if (i == 349) return(536608768);
   if (i == 350) return(435175423);
   if (i == 351) return(15);
   if (i == 355) return(536870656);
   if (i == 356) return(134217727);
   if (i == 357) return(536739840);
   if (i == 358) return(536354815);
   if (i == 359) return(15);
   return(0);
}
int groundRow_18(int i = 0)
{
   if (i == 361) return(1835008);
   if (i == 363) return(536870784);
   if (i == 364) return(268435455);
   if (i == 365) return(536805376);
   if (i == 366) return(536748031);
   if (i == 367) return(7);
   if (i == 369) return(4063232);
   if (i == 371) return(536870848);
   if (i == 372) return(536870911);
   if (i == 373) return(536838144);
   if (i == 374) return(536813567);
   if (i == 375) return(3);
   if (i == 377) return(16646144);
   if (i == 378) return(410517888);
   if (i == 379) return(536870895);
   return(0);
}
int groundRow_19(int i = 0)
{
   if (i == 380) return(536870911);
   if (i == 381) return(536854531);
   if (i == 382) return(533712783);
   if (i == 383) return(1);
   if (i == 385) return(536739840);
   if (i == 386) return(536870880);
   if (i == 387) return(536870911);
   if (i == 388) return(536870911);
   if (i == 389) return(536866831);
   if (i == 390) return(535814919);
   if (i == 393) return(536805376);
   if (i == 394) return(536870911);
   if (i == 395) return(536870911);
   if (i == 396) return(536870911);
   if (i == 397) return(536870911);
   if (i == 398) return(268431559);
   return(0);
}
int groundRow_20(int i = 0)
{
   if (i == 401) return(536805376);
   if (i == 402) return(536870911);
   if (i == 403) return(536870911);
   if (i == 404) return(536870911);
   if (i == 405) return(536870911);
   if (i == 406) return(134200419);
   if (i == 408) return(31457280);
   if (i == 409) return(536805376);
   if (i == 410) return(536870911);
   if (i == 411) return(536870911);
   if (i == 412) return(536870911);
   if (i == 413) return(536870911);
   if (i == 414) return(67059577);
   if (i == 416) return(31457280);
   if (i == 417) return(536805376);
   if (i == 418) return(536870911);
   if (i == 419) return(536870911);
   return(0);
}
int groundRow_21(int i = 0)
{
   if (i == 420) return(536858239);
   if (i == 421) return(268435455);
   if (i == 422) return(16760588);
   if (i == 424) return(58720352);
   if (i == 425) return(536838147);
   if (i == 426) return(536870911);
   if (i == 427) return(536870911);
   if (i == 428) return(536839711);
   if (i == 429) return(67108863);
   if (i == 430) return(8388559);
   if (i == 432) return(528482431);
   if (i == 433) return(536838151);
   if (i == 434) return(536870911);
   if (i == 435) return(536870911);
   if (i == 436) return(536805383);
   if (i == 437) return(301989887);
   if (i == 438) return(2096615);
   return(0);
}
int groundRow_22(int i = 0)
{
   if (i == 440) return(532676735);
   if (i == 441) return(536854591);
   if (i == 442) return(536870911);
   if (i == 443) return(536870911);
   if (i == 444) return(536805379);
   if (i == 445) return(419430399);
   if (i == 446) return(522727);
   if (i == 448) return(532676735);
   if (i == 449) return(536854783);
   if (i == 450) return(536870911);
   if (i == 451) return(402653183);
   if (i == 452) return(536805379);
   if (i == 453) return(505413631);
   if (i == 454) return(131055);
   if (i == 456) return(532676671);
   if (i == 457) return(536863743);
   if (i == 458) return(536870911);
   if (i == 459) return(402653183);
   return(0);
}
int groundRow_23(int i = 0)
{
   if (i == 460) return(536854531);
   if (i == 461) return(52428799);
   if (i == 462) return(32719);
   if (i == 464) return(534773823);
   if (i == 465) return(536870815);
   if (i == 466) return(535953407);
   if (i == 467) return(536870911);
   if (i == 468) return(536862721);
   if (i == 469) return(27262975);
   if (i == 470) return(16286);
   if (i == 472) return(535822847);
   if (i == 473) return(536870815);
   if (i == 474) return(532709375);
   if (i == 475) return(536870911);
   if (i == 476) return(536862720);
   if (i == 477) return(209715199);
   if (i == 478) return(3902);
   return(0);
}
int groundRow_24(int i = 0)
{
   if (i == 480) return(536348671);
   if (i == 481) return(536870911);
   if (i == 482) return(520110079);
   if (i == 483) return(268435455);
   if (i == 484) return(536469504);
   if (i == 485) return(507510783);
   if (i == 486) return(1020);
   if (i == 488) return(536625151);
   if (i == 489) return(536870911);
   if (i == 490) return(503324671);
   if (i == 491) return(134217727);
   if (i == 492) return(536707072);
   if (i == 493) return(530579455);
   if (i == 494) return(505);
   if (i == 496) return(536756223);
   if (i == 497) return(536870911);
   if (i == 498) return(469770239);
   if (i == 499) return(67108863);
   return(0);
}
int groundRow_25(int i = 0)
{
   if (i == 500) return(536805376);
   if (i == 501) return(398983167);
   if (i == 502) return(251);
   if (i == 504) return(536870911);
   if (i == 505) return(536870911);
   if (i == 506) return(402661375);
   if (i == 507) return(33554431);
   if (i == 508) return(536739840);
   if (i == 509) return(334757884);
   if (i == 510) return(63);
   if (i == 512) return(536870911);
   if (i == 513) return(536870911);
   if (i == 514) return(268443647);
   if (i == 515) return(16777215);
   if (i == 516) return(536739840);
   if (i == 517) return(536412156);
   if (i == 518) return(31);
   return(0);
}
int groundRow_26(int i = 0)
{
   if (i == 520) return(536870911);
   if (i == 521) return(536870911);
   if (i == 522) return(268439551);
   if (i == 523) return(8388607);
   if (i == 524) return(536608768);
   if (i == 525) return(536674300);
   if (i == 526) return(7);
   if (i == 528) return(536870911);
   if (i == 529) return(536870911);
   if (i == 530) return(402657279);
   if (i == 531) return(1966077);
   if (i == 532) return(536346624);
   if (i == 533) return(530382844);
   if (i == 534) return(3);
   if (i == 536) return(536870911);
   if (i == 537) return(536870911);
   if (i == 538) return(402661375);
   if (i == 539) return(1048573);
   return(0);
}
int groundRow_27(int i = 0)
{
   if (i == 540) return(133169152);
   if (i == 541) return(530448380);
   if (i == 542) return(1);
   if (i == 544) return(536870911);
   if (i == 545) return(536870911);
   if (i == 546) return(268468223);
   if (i == 547) return(524287);
   if (i == 548) return(266338304);
   if (i == 549) return(536477688);
   if (i == 550) return(1);
   if (i == 552) return(536870911);
   if (i == 553) return(536870911);
   if (i == 554) return(32767);
   if (i == 555) return(262143);
   if (i == 556) return(264241152);
   if (i == 557) return(536477688);
   if (i == 558) return(1);
   return(0);
}
int groundRow_28(int i = 0)
{
   if (i == 560) return(528481255);
   if (i == 561) return(536862524);
   if (i == 562) return(4095);
   if (i == 563) return(65534);
   if (i == 564) return(528482304);
   if (i == 565) return(536477689);
   if (i == 566) return(3);
   if (i == 568) return(511703527);
   if (i == 569) return(335531836);
   if (i == 570) return(2023);
   if (i == 571) return(65532);
   if (i == 572) return(520093696);
   if (i == 573) return(536477689);
   if (i == 574) return(1);
   if (i == 576) return(536870887);
   if (i == 577) return(536870716);
   if (i == 578) return(999);
   if (i == 579) return(32760);
   return(0);
}
int groundRow_29(int i = 0)
{
   if (i == 580) return(503316480);
   if (i == 581) return(267649009);
   if (i == 584) return(536870911);
   if (i == 585) return(536870911);
   if (i == 586) return(255);
   if (i == 587) return(2032);
   if (i == 588) return(503316480);
   if (i == 589) return(133431281);
   if (i == 592) return(534781951);
   if (i == 593) return(65535);
   if (i == 594) return(124);
   if (i == 597) return(267649011);
   return(0);
}
int groundRow_30(int i = 0)
{
   if (i == 600) return(31);
   if (i == 601) return(255);
   if (i == 602) return(28);
   if (i == 605) return(536084464);
   if (i == 608) return(31);
   if (i == 609) return(255);
   if (i == 613) return(536084464);
   if (i == 616) return(31);
   if (i == 617) return(255);
   return(0);
}
int groundRow_31(int i = 0)
{
   if (i == 621) return(535298032);
   if (i == 622) return(1);
   if (i == 624) return(31);
   if (i == 625) return(255);
   if (i == 629) return(535298016);
   if (i == 630) return(1);
   if (i == 632) return(31);
   if (i == 633) return(255);
   if (i == 637) return(535298016);
   if (i == 638) return(3);
   return(0);
}
int groundRow_32(int i = 0)
{
   if (i == 640) return(3);
   if (i == 641) return(255);
   if (i == 645) return(535298016);
   if (i == 646) return(7);
   if (i == 649) return(255);
   if (i == 653) return(535822304);
   if (i == 654) return(15);
   if (i == 657) return(255);
   return(0);
}
int groundRow_33(int i = 0)
{
   if (i == 661) return(533725152);
   if (i == 662) return(63);
   if (i == 665) return(255);
   if (i == 669) return(533725152);
   if (i == 670) return(63);
   if (i == 673) return(255);
   if (i == 677) return(332398560);
   if (i == 678) return(127);
   return(0);
}
int groundRow_34(int i = 0)
{
   if (i == 681) return(255);
   if (i == 685) return(298844096);
   if (i == 686) return(127);
   if (i == 693) return(10485632);
   if (i == 694) return(127);
   return(0);
}
int groundRow_35(int i = 0)
{
   if (i == 701) return(2096128);
   if (i == 702) return(126);
   if (i == 709) return(2095104);
   if (i == 710) return(254);
   if (i == 717) return(2093056);
   if (i == 718) return(254);
   return(0);
}
int groundRow_36(int i = 0)
{
   if (i == 725) return(4186112);
   if (i == 726) return(254);
   if (i == 732) return(402653184);
   if (i == 733) return(8380431);
   if (i == 734) return(254);
   return(0);
}
int groundRow_37(int i = 0)
{
   if (i == 740) return(402653184);
   if (i == 741) return(8372351);
   if (i == 742) return(254);
   if (i == 748) return(268435456);
   if (i == 749) return(8356095);
   if (i == 750) return(508);
   if (i == 756) return(268435456);
   if (i == 757) return(16713727);
   if (i == 758) return(504);
   return(0);
}
int groundRow_38(int i = 0)
{
   if (i == 765) return(16713727);
   if (i == 766) return(504);
   if (i == 773) return(16715775);
   if (i == 774) return(504);
   return(0);
}
int groundRow_39(int i = 0)
{
   if (i == 781) return(16719870);
   if (i == 782) return(4600);
   if (i == 789) return(33431550);
   if (i == 790) return(65528);
   if (i == 797) return(33431436);
   if (i == 798) return(131056);
   return(0);
}
int groundRow_40(int i = 0)
{
   if (i == 805) return(33439492);
   if (i == 806) return(262128);
   if (i == 813) return(66993924);
   if (i == 814) return(524272);
   return(0);
}
int groundRow_41(int i = 0)
{
   if (i == 821) return(66862988);
   if (i == 822) return(1048560);
   if (i == 829) return(66994140);
   if (i == 830) return(1048560);
   if (i == 837) return(66994172);
   if (i == 838) return(2097136);
   return(0);
}
int groundRow_42(int i = 0)
{
   if (i == 845) return(66994172);
   if (i == 846) return(2097136);
   if (i == 853) return(66994168);
   if (i == 854) return(2097136);
   return(0);
}
int groundRow_43(int i = 0)
{
   if (i == 861) return(67059696);
   if (i == 862) return(4194288);
   if (i == 869) return(67059456);
   if (i == 870) return(4194296);
   if (i == 877) return(67059456);
   if (i == 878) return(16777212);
   return(0);
}
int groundRow_44(int i = 0)
{
   if (i == 885) return(67059584);
   if (i == 886) return(16777214);
   if (i == 887) return(32);
   if (i == 893) return(33505024);
   if (i == 894) return(33554431);
   if (i == 895) return(56);
   return(0);
}
int groundRow_45(int i = 0)
{
   if (i == 901) return(33496576);
   if (i == 902) return(33554431);
   if (i == 903) return(60);
   if (i == 909) return(335494144);
   if (i == 910) return(67108863);
   if (i == 911) return(63);
   if (i == 917) return(536868864);
   if (i == 918) return(536870911);
   if (i == 919) return(127);
   return(0);
}
int groundRow_46(int i = 0)
{
   if (i == 925) return(536860672);
   if (i == 926) return(536870911);
   if (i == 927) return(127);
   if (i == 933) return(536838144);
   if (i == 934) return(536870911);
   if (i == 935) return(127);
   return(0);
}
int groundRow_47(int i = 0)
{
   if (i == 941) return(536854528);
   if (i == 942) return(536870911);
   if (i == 943) return(63);
   if (i == 949) return(536854528);
   if (i == 950) return(536870911);
   if (i == 951) return(63);
   if (i == 957) return(536657920);
   if (i == 958) return(536608767);
   if (i == 959) return(63);
   return(0);
}
int groundRow_48(int i = 0)
{
   if (i == 965) return(536608768);
   if (i == 966) return(532807679);
   if (i == 967) return(63);
   if (i == 973) return(536608768);
   if (i == 974) return(532709375);
   if (i == 975) return(63);
   return(0);
}
int groundRow_49(int i = 0)
{
   if (i == 981) return(536739840);
   if (i == 982) return(532692991);
   if (i == 983) return(31);
   if (i == 989) return(536739840);
   if (i == 990) return(532684799);
   if (i == 991) return(31);
   if (i == 997) return(536608768);
   if (i == 998) return(532684799);
   if (i == 999) return(15);
   return(0);
}
int groundRow_50(int i = 0)
{
   if (i == 1005) return(536346624);
   if (i == 1006) return(532680703);
   if (i == 1007) return(7);
   if (i == 1013) return(527433728);
   if (i == 1014) return(528484351);
   if (i == 1015) return(7);
   return(0);
}
int groundRow_51(int i = 0)
{
   if (i == 1021) return(509607936);
   if (i == 1022) return(503317503);
   if (i == 1023) return(3);
   if (i == 1029) return(520093696);
   if (i == 1030) return(511);
   if (i == 1037) return(528482304);
   if (i == 1038) return(255);
   return(0);
}
int groundRow_52(int i = 0)
{
   if (i == 1045) return(528482304);
   if (i == 1046) return(127);
   if (i == 1053) return(318767104);
   if (i == 1054) return(63);
   return(0);
}
int groundRow_53(int i = 0)
{
   if (i == 1061) return(268435456);
   if (i == 1062) return(63);
   if (i == 1069) return(520093696);
   if (i == 1070) return(31);
   if (i == 1077) return(528482304);
   if (i == 1078) return(15);
   return(0);
}
int groundRow_54(int i = 0)
{
   if (i == 1085) return(520093696);
   if (i == 1086) return(15);
   return(0);
}
int groundRow__0(int i = 0)
{
   if (i < 20) return(groundRow_0(i));
   if (i < 40) return(groundRow_1(i));
   if (i < 60) return(groundRow_2(i));
   if (i < 80) return(groundRow_3(i));
   if (i < 100) return(groundRow_4(i));
   if (i < 120) return(groundRow_5(i));
   if (i < 140) return(groundRow_6(i));
   if (i < 160) return(groundRow_7(i));
   if (i < 180) return(groundRow_8(i));
   if (i < 200) return(groundRow_9(i));
   return(0);
}
int groundRow__1(int i = 0)
{
   if (i < 220) return(groundRow_10(i));
   if (i < 240) return(groundRow_11(i));
   if (i < 260) return(groundRow_12(i));
   if (i < 280) return(groundRow_13(i));
   if (i < 300) return(groundRow_14(i));
   if (i < 320) return(groundRow_15(i));
   if (i < 340) return(groundRow_16(i));
   if (i < 360) return(groundRow_17(i));
   if (i < 380) return(groundRow_18(i));
   if (i < 400) return(groundRow_19(i));
   return(0);
}
int groundRow__2(int i = 0)
{
   if (i < 420) return(groundRow_20(i));
   if (i < 440) return(groundRow_21(i));
   if (i < 460) return(groundRow_22(i));
   if (i < 480) return(groundRow_23(i));
   if (i < 500) return(groundRow_24(i));
   if (i < 520) return(groundRow_25(i));
   if (i < 540) return(groundRow_26(i));
   if (i < 560) return(groundRow_27(i));
   if (i < 580) return(groundRow_28(i));
   if (i < 600) return(groundRow_29(i));
   return(0);
}
int groundRow__3(int i = 0)
{
   if (i < 620) return(groundRow_30(i));
   if (i < 640) return(groundRow_31(i));
   if (i < 660) return(groundRow_32(i));
   if (i < 680) return(groundRow_33(i));
   if (i < 700) return(groundRow_34(i));
   if (i < 720) return(groundRow_35(i));
   if (i < 740) return(groundRow_36(i));
   if (i < 760) return(groundRow_37(i));
   if (i < 780) return(groundRow_38(i));
   if (i < 800) return(groundRow_39(i));
   return(0);
}
int groundRow__4(int i = 0)
{
   if (i < 820) return(groundRow_40(i));
   if (i < 840) return(groundRow_41(i));
   if (i < 860) return(groundRow_42(i));
   if (i < 880) return(groundRow_43(i));
   if (i < 900) return(groundRow_44(i));
   if (i < 920) return(groundRow_45(i));
   if (i < 940) return(groundRow_46(i));
   if (i < 960) return(groundRow_47(i));
   if (i < 980) return(groundRow_48(i));
   if (i < 1000) return(groundRow_49(i));
   return(0);
}
int groundRow__5(int i = 0)
{
   if (i < 1020) return(groundRow_50(i));
   if (i < 1040) return(groundRow_51(i));
   if (i < 1060) return(groundRow_52(i));
   if (i < 1080) return(groundRow_53(i));
   if (i < 1100) return(groundRow_54(i));
   if (i < 1120) return(0);
   if (i < 1140) return(0);
   if (i < 1160) return(0);
   if (i < 1180) return(0);
   if (i < 1200) return(0);
   return(0);
}
int groundRow(int i = 0)
{
   if (i < 200) return(groundRow__0(i));
   if (i < 400) return(groundRow__1(i));
   if (i < 600) return(groundRow__2(i));
   if (i < 800) return(groundRow__3(i));
   if (i < 1000) return(groundRow__4(i));
   if (i < 1200) return(groundRow__5(i));
   return(0);
}
vector gWas0 = cInvalidVector;
vector gWas1 = cInvalidVector;
vector gWas2 = cInvalidVector;
vector gWas3 = cInvalidVector;
vector gWas4 = cInvalidVector;
vector gWas5 = cInvalidVector;
vector gWas6 = cInvalidVector;
vector gWas7 = cInvalidVector;
vector gWas8 = cInvalidVector;
vector gWas9 = cInvalidVector;
vector gWas10 = cInvalidVector;
vector gWas11 = cInvalidVector;
vector gWas12 = cInvalidVector;
vector gWas13 = cInvalidVector;
vector gWas14 = cInvalidVector;
vector gWas15 = cInvalidVector;
vector gWas16 = cInvalidVector;
vector gWas17 = cInvalidVector;
vector gWas18 = cInvalidVector;
vector gWas19 = cInvalidVector;
vector gWas20 = cInvalidVector;
vector gWas21 = cInvalidVector;
vector gWas22 = cInvalidVector;
vector gWas23 = cInvalidVector;
vector gWas24 = cInvalidVector;
vector gWas25 = cInvalidVector;
vector gWas26 = cInvalidVector;
vector gWas27 = cInvalidVector;
vector gWas28 = cInvalidVector;
vector gWas29 = cInvalidVector;
vector gWas30 = cInvalidVector;
vector gWas31 = cInvalidVector;
vector gWas32 = cInvalidVector;
vector gWas33 = cInvalidVector;
vector gWas34 = cInvalidVector;
vector gWas35 = cInvalidVector;
vector gWas36 = cInvalidVector;
vector gWas37 = cInvalidVector;
vector gWas38 = cInvalidVector;
vector gWas39 = cInvalidVector;
vector gWas40 = cInvalidVector;
vector gWas41 = cInvalidVector;
vector gWas42 = cInvalidVector;
vector gWas43 = cInvalidVector;
vector gWas44 = cInvalidVector;
vector gWas45 = cInvalidVector;
vector gWas46 = cInvalidVector;
vector gWas47 = cInvalidVector;
vector gWas48 = cInvalidVector;
vector gWas49 = cInvalidVector;
vector gWas50 = cInvalidVector;
vector gWas51 = cInvalidVector;
vector gWas52 = cInvalidVector;
vector gWas53 = cInvalidVector;
vector gWas54 = cInvalidVector;
vector gWas55 = cInvalidVector;
vector gWas56 = cInvalidVector;
vector gWas57 = cInvalidVector;
vector gWas58 = cInvalidVector;
vector gWas59 = cInvalidVector;
vector gWas60 = cInvalidVector;
vector gWas61 = cInvalidVector;
vector gWas62 = cInvalidVector;
vector gWas63 = cInvalidVector;
vector gWas64 = cInvalidVector;
vector gWas65 = cInvalidVector;
vector gWas66 = cInvalidVector;
vector gWas67 = cInvalidVector;
vector gWas68 = cInvalidVector;
vector gWas69 = cInvalidVector;
vector gWas70 = cInvalidVector;
vector gWas71 = cInvalidVector;
vector gWas72 = cInvalidVector;
vector gWas73 = cInvalidVector;
vector gWas74 = cInvalidVector;
vector gWas75 = cInvalidVector;
vector gWas76 = cInvalidVector;
vector gWas77 = cInvalidVector;
vector gWas78 = cInvalidVector;
vector gWas79 = cInvalidVector;
vector getWas(int i = 0)
{
   if (i == 0) return(gWas0);
   if (i == 1) return(gWas1);
   if (i == 2) return(gWas2);
   if (i == 3) return(gWas3);
   if (i == 4) return(gWas4);
   if (i == 5) return(gWas5);
   if (i == 6) return(gWas6);
   if (i == 7) return(gWas7);
   if (i == 8) return(gWas8);
   if (i == 9) return(gWas9);
   if (i == 10) return(gWas10);
   if (i == 11) return(gWas11);
   if (i == 12) return(gWas12);
   if (i == 13) return(gWas13);
   if (i == 14) return(gWas14);
   if (i == 15) return(gWas15);
   if (i == 16) return(gWas16);
   if (i == 17) return(gWas17);
   if (i == 18) return(gWas18);
   if (i == 19) return(gWas19);
   if (i == 20) return(gWas20);
   if (i == 21) return(gWas21);
   if (i == 22) return(gWas22);
   if (i == 23) return(gWas23);
   if (i == 24) return(gWas24);
   if (i == 25) return(gWas25);
   if (i == 26) return(gWas26);
   if (i == 27) return(gWas27);
   if (i == 28) return(gWas28);
   if (i == 29) return(gWas29);
   if (i == 30) return(gWas30);
   if (i == 31) return(gWas31);
   if (i == 32) return(gWas32);
   if (i == 33) return(gWas33);
   if (i == 34) return(gWas34);
   if (i == 35) return(gWas35);
   if (i == 36) return(gWas36);
   if (i == 37) return(gWas37);
   if (i == 38) return(gWas38);
   if (i == 39) return(gWas39);
   if (i == 40) return(gWas40);
   if (i == 41) return(gWas41);
   if (i == 42) return(gWas42);
   if (i == 43) return(gWas43);
   if (i == 44) return(gWas44);
   if (i == 45) return(gWas45);
   if (i == 46) return(gWas46);
   if (i == 47) return(gWas47);
   if (i == 48) return(gWas48);
   if (i == 49) return(gWas49);
   if (i == 50) return(gWas50);
   if (i == 51) return(gWas51);
   if (i == 52) return(gWas52);
   if (i == 53) return(gWas53);
   if (i == 54) return(gWas54);
   if (i == 55) return(gWas55);
   if (i == 56) return(gWas56);
   if (i == 57) return(gWas57);
   if (i == 58) return(gWas58);
   if (i == 59) return(gWas59);
   if (i == 60) return(gWas60);
   if (i == 61) return(gWas61);
   if (i == 62) return(gWas62);
   if (i == 63) return(gWas63);
   if (i == 64) return(gWas64);
   if (i == 65) return(gWas65);
   if (i == 66) return(gWas66);
   if (i == 67) return(gWas67);
   if (i == 68) return(gWas68);
   if (i == 69) return(gWas69);
   if (i == 70) return(gWas70);
   if (i == 71) return(gWas71);
   if (i == 72) return(gWas72);
   if (i == 73) return(gWas73);
   if (i == 74) return(gWas74);
   if (i == 75) return(gWas75);
   if (i == 76) return(gWas76);
   if (i == 77) return(gWas77);
   if (i == 78) return(gWas78);
   if (i == 79) return(gWas79);
   return(cInvalidVector);
}
void setWas(int i = 0, vector v = cInvalidVector)
{
   if (i == 0) gWas0 = v;
   if (i == 1) gWas1 = v;
   if (i == 2) gWas2 = v;
   if (i == 3) gWas3 = v;
   if (i == 4) gWas4 = v;
   if (i == 5) gWas5 = v;
   if (i == 6) gWas6 = v;
   if (i == 7) gWas7 = v;
   if (i == 8) gWas8 = v;
   if (i == 9) gWas9 = v;
   if (i == 10) gWas10 = v;
   if (i == 11) gWas11 = v;
   if (i == 12) gWas12 = v;
   if (i == 13) gWas13 = v;
   if (i == 14) gWas14 = v;
   if (i == 15) gWas15 = v;
   if (i == 16) gWas16 = v;
   if (i == 17) gWas17 = v;
   if (i == 18) gWas18 = v;
   if (i == 19) gWas19 = v;
   if (i == 20) gWas20 = v;
   if (i == 21) gWas21 = v;
   if (i == 22) gWas22 = v;
   if (i == 23) gWas23 = v;
   if (i == 24) gWas24 = v;
   if (i == 25) gWas25 = v;
   if (i == 26) gWas26 = v;
   if (i == 27) gWas27 = v;
   if (i == 28) gWas28 = v;
   if (i == 29) gWas29 = v;
   if (i == 30) gWas30 = v;
   if (i == 31) gWas31 = v;
   if (i == 32) gWas32 = v;
   if (i == 33) gWas33 = v;
   if (i == 34) gWas34 = v;
   if (i == 35) gWas35 = v;
   if (i == 36) gWas36 = v;
   if (i == 37) gWas37 = v;
   if (i == 38) gWas38 = v;
   if (i == 39) gWas39 = v;
   if (i == 40) gWas40 = v;
   if (i == 41) gWas41 = v;
   if (i == 42) gWas42 = v;
   if (i == 43) gWas43 = v;
   if (i == 44) gWas44 = v;
   if (i == 45) gWas45 = v;
   if (i == 46) gWas46 = v;
   if (i == 47) gWas47 = v;
   if (i == 48) gWas48 = v;
   if (i == 49) gWas49 = v;
   if (i == 50) gWas50 = v;
   if (i == 51) gWas51 = v;
   if (i == 52) gWas52 = v;
   if (i == 53) gWas53 = v;
   if (i == 54) gWas54 = v;
   if (i == 55) gWas55 = v;
   if (i == 56) gWas56 = v;
   if (i == 57) gWas57 = v;
   if (i == 58) gWas58 = v;
   if (i == 59) gWas59 = v;
   if (i == 60) gWas60 = v;
   if (i == 61) gWas61 = v;
   if (i == 62) gWas62 = v;
   if (i == 63) gWas63 = v;
   if (i == 64) gWas64 = v;
   if (i == 65) gWas65 = v;
   if (i == 66) gWas66 = v;
   if (i == 67) gWas67 = v;
   if (i == 68) gWas68 = v;
   if (i == 69) gWas69 = v;
   if (i == 70) gWas70 = v;
   if (i == 71) gWas71 = v;
   if (i == 72) gWas72 = v;
   if (i == 73) gWas73 = v;
   if (i == 74) gWas74 = v;
   if (i == 75) gWas75 = v;
   if (i == 76) gWas76 = v;
   if (i == 77) gWas77 = v;
   if (i == 78) gWas78 = v;
   if (i == 79) gWas79 = v;
}
vector gSpeed0 = cInvalidVector;
vector gSpeed1 = cInvalidVector;
vector gSpeed2 = cInvalidVector;
vector gSpeed3 = cInvalidVector;
vector gSpeed4 = cInvalidVector;
vector gSpeed5 = cInvalidVector;
vector gSpeed6 = cInvalidVector;
vector gSpeed7 = cInvalidVector;
vector gSpeed8 = cInvalidVector;
vector gSpeed9 = cInvalidVector;
vector gSpeed10 = cInvalidVector;
vector gSpeed11 = cInvalidVector;
vector gSpeed12 = cInvalidVector;
vector gSpeed13 = cInvalidVector;
vector gSpeed14 = cInvalidVector;
vector gSpeed15 = cInvalidVector;
vector gSpeed16 = cInvalidVector;
vector gSpeed17 = cInvalidVector;
vector gSpeed18 = cInvalidVector;
vector gSpeed19 = cInvalidVector;
vector gSpeed20 = cInvalidVector;
vector gSpeed21 = cInvalidVector;
vector gSpeed22 = cInvalidVector;
vector gSpeed23 = cInvalidVector;
vector gSpeed24 = cInvalidVector;
vector gSpeed25 = cInvalidVector;
vector gSpeed26 = cInvalidVector;
vector gSpeed27 = cInvalidVector;
vector gSpeed28 = cInvalidVector;
vector gSpeed29 = cInvalidVector;
vector gSpeed30 = cInvalidVector;
vector gSpeed31 = cInvalidVector;
vector gSpeed32 = cInvalidVector;
vector gSpeed33 = cInvalidVector;
vector gSpeed34 = cInvalidVector;
vector gSpeed35 = cInvalidVector;
vector gSpeed36 = cInvalidVector;
vector gSpeed37 = cInvalidVector;
vector gSpeed38 = cInvalidVector;
vector gSpeed39 = cInvalidVector;
vector gSpeed40 = cInvalidVector;
vector gSpeed41 = cInvalidVector;
vector gSpeed42 = cInvalidVector;
vector gSpeed43 = cInvalidVector;
vector gSpeed44 = cInvalidVector;
vector gSpeed45 = cInvalidVector;
vector gSpeed46 = cInvalidVector;
vector gSpeed47 = cInvalidVector;
vector gSpeed48 = cInvalidVector;
vector gSpeed49 = cInvalidVector;
vector gSpeed50 = cInvalidVector;
vector gSpeed51 = cInvalidVector;
vector gSpeed52 = cInvalidVector;
vector gSpeed53 = cInvalidVector;
vector gSpeed54 = cInvalidVector;
vector gSpeed55 = cInvalidVector;
vector gSpeed56 = cInvalidVector;
vector gSpeed57 = cInvalidVector;
vector gSpeed58 = cInvalidVector;
vector gSpeed59 = cInvalidVector;
vector gSpeed60 = cInvalidVector;
vector gSpeed61 = cInvalidVector;
vector gSpeed62 = cInvalidVector;
vector gSpeed63 = cInvalidVector;
vector gSpeed64 = cInvalidVector;
vector gSpeed65 = cInvalidVector;
vector gSpeed66 = cInvalidVector;
vector gSpeed67 = cInvalidVector;
vector gSpeed68 = cInvalidVector;
vector gSpeed69 = cInvalidVector;
vector gSpeed70 = cInvalidVector;
vector gSpeed71 = cInvalidVector;
vector gSpeed72 = cInvalidVector;
vector gSpeed73 = cInvalidVector;
vector gSpeed74 = cInvalidVector;
vector gSpeed75 = cInvalidVector;
vector gSpeed76 = cInvalidVector;
vector gSpeed77 = cInvalidVector;
vector gSpeed78 = cInvalidVector;
vector gSpeed79 = cInvalidVector;
vector getSpeed(int i = 0)
{
   if (i == 0) return(gSpeed0);
   if (i == 1) return(gSpeed1);
   if (i == 2) return(gSpeed2);
   if (i == 3) return(gSpeed3);
   if (i == 4) return(gSpeed4);
   if (i == 5) return(gSpeed5);
   if (i == 6) return(gSpeed6);
   if (i == 7) return(gSpeed7);
   if (i == 8) return(gSpeed8);
   if (i == 9) return(gSpeed9);
   if (i == 10) return(gSpeed10);
   if (i == 11) return(gSpeed11);
   if (i == 12) return(gSpeed12);
   if (i == 13) return(gSpeed13);
   if (i == 14) return(gSpeed14);
   if (i == 15) return(gSpeed15);
   if (i == 16) return(gSpeed16);
   if (i == 17) return(gSpeed17);
   if (i == 18) return(gSpeed18);
   if (i == 19) return(gSpeed19);
   if (i == 20) return(gSpeed20);
   if (i == 21) return(gSpeed21);
   if (i == 22) return(gSpeed22);
   if (i == 23) return(gSpeed23);
   if (i == 24) return(gSpeed24);
   if (i == 25) return(gSpeed25);
   if (i == 26) return(gSpeed26);
   if (i == 27) return(gSpeed27);
   if (i == 28) return(gSpeed28);
   if (i == 29) return(gSpeed29);
   if (i == 30) return(gSpeed30);
   if (i == 31) return(gSpeed31);
   if (i == 32) return(gSpeed32);
   if (i == 33) return(gSpeed33);
   if (i == 34) return(gSpeed34);
   if (i == 35) return(gSpeed35);
   if (i == 36) return(gSpeed36);
   if (i == 37) return(gSpeed37);
   if (i == 38) return(gSpeed38);
   if (i == 39) return(gSpeed39);
   if (i == 40) return(gSpeed40);
   if (i == 41) return(gSpeed41);
   if (i == 42) return(gSpeed42);
   if (i == 43) return(gSpeed43);
   if (i == 44) return(gSpeed44);
   if (i == 45) return(gSpeed45);
   if (i == 46) return(gSpeed46);
   if (i == 47) return(gSpeed47);
   if (i == 48) return(gSpeed48);
   if (i == 49) return(gSpeed49);
   if (i == 50) return(gSpeed50);
   if (i == 51) return(gSpeed51);
   if (i == 52) return(gSpeed52);
   if (i == 53) return(gSpeed53);
   if (i == 54) return(gSpeed54);
   if (i == 55) return(gSpeed55);
   if (i == 56) return(gSpeed56);
   if (i == 57) return(gSpeed57);
   if (i == 58) return(gSpeed58);
   if (i == 59) return(gSpeed59);
   if (i == 60) return(gSpeed60);
   if (i == 61) return(gSpeed61);
   if (i == 62) return(gSpeed62);
   if (i == 63) return(gSpeed63);
   if (i == 64) return(gSpeed64);
   if (i == 65) return(gSpeed65);
   if (i == 66) return(gSpeed66);
   if (i == 67) return(gSpeed67);
   if (i == 68) return(gSpeed68);
   if (i == 69) return(gSpeed69);
   if (i == 70) return(gSpeed70);
   if (i == 71) return(gSpeed71);
   if (i == 72) return(gSpeed72);
   if (i == 73) return(gSpeed73);
   if (i == 74) return(gSpeed74);
   if (i == 75) return(gSpeed75);
   if (i == 76) return(gSpeed76);
   if (i == 77) return(gSpeed77);
   if (i == 78) return(gSpeed78);
   if (i == 79) return(gSpeed79);
   return(cInvalidVector);
}
void setSpeed(int i = 0, vector v = cInvalidVector)
{
   if (i == 0) gSpeed0 = v;
   if (i == 1) gSpeed1 = v;
   if (i == 2) gSpeed2 = v;
   if (i == 3) gSpeed3 = v;
   if (i == 4) gSpeed4 = v;
   if (i == 5) gSpeed5 = v;
   if (i == 6) gSpeed6 = v;
   if (i == 7) gSpeed7 = v;
   if (i == 8) gSpeed8 = v;
   if (i == 9) gSpeed9 = v;
   if (i == 10) gSpeed10 = v;
   if (i == 11) gSpeed11 = v;
   if (i == 12) gSpeed12 = v;
   if (i == 13) gSpeed13 = v;
   if (i == 14) gSpeed14 = v;
   if (i == 15) gSpeed15 = v;
   if (i == 16) gSpeed16 = v;
   if (i == 17) gSpeed17 = v;
   if (i == 18) gSpeed18 = v;
   if (i == 19) gSpeed19 = v;
   if (i == 20) gSpeed20 = v;
   if (i == 21) gSpeed21 = v;
   if (i == 22) gSpeed22 = v;
   if (i == 23) gSpeed23 = v;
   if (i == 24) gSpeed24 = v;
   if (i == 25) gSpeed25 = v;
   if (i == 26) gSpeed26 = v;
   if (i == 27) gSpeed27 = v;
   if (i == 28) gSpeed28 = v;
   if (i == 29) gSpeed29 = v;
   if (i == 30) gSpeed30 = v;
   if (i == 31) gSpeed31 = v;
   if (i == 32) gSpeed32 = v;
   if (i == 33) gSpeed33 = v;
   if (i == 34) gSpeed34 = v;
   if (i == 35) gSpeed35 = v;
   if (i == 36) gSpeed36 = v;
   if (i == 37) gSpeed37 = v;
   if (i == 38) gSpeed38 = v;
   if (i == 39) gSpeed39 = v;
   if (i == 40) gSpeed40 = v;
   if (i == 41) gSpeed41 = v;
   if (i == 42) gSpeed42 = v;
   if (i == 43) gSpeed43 = v;
   if (i == 44) gSpeed44 = v;
   if (i == 45) gSpeed45 = v;
   if (i == 46) gSpeed46 = v;
   if (i == 47) gSpeed47 = v;
   if (i == 48) gSpeed48 = v;
   if (i == 49) gSpeed49 = v;
   if (i == 50) gSpeed50 = v;
   if (i == 51) gSpeed51 = v;
   if (i == 52) gSpeed52 = v;
   if (i == 53) gSpeed53 = v;
   if (i == 54) gSpeed54 = v;
   if (i == 55) gSpeed55 = v;
   if (i == 56) gSpeed56 = v;
   if (i == 57) gSpeed57 = v;
   if (i == 58) gSpeed58 = v;
   if (i == 59) gSpeed59 = v;
   if (i == 60) gSpeed60 = v;
   if (i == 61) gSpeed61 = v;
   if (i == 62) gSpeed62 = v;
   if (i == 63) gSpeed63 = v;
   if (i == 64) gSpeed64 = v;
   if (i == 65) gSpeed65 = v;
   if (i == 66) gSpeed66 = v;
   if (i == 67) gSpeed67 = v;
   if (i == 68) gSpeed68 = v;
   if (i == 69) gSpeed69 = v;
   if (i == 70) gSpeed70 = v;
   if (i == 71) gSpeed71 = v;
   if (i == 72) gSpeed72 = v;
   if (i == 73) gSpeed73 = v;
   if (i == 74) gSpeed74 = v;
   if (i == 75) gSpeed75 = v;
   if (i == 76) gSpeed76 = v;
   if (i == 77) gSpeed77 = v;
   if (i == 78) gSpeed78 = v;
   if (i == 79) gSpeed79 = v;
}
vector gGoal0 = cInvalidVector;
vector gGoal1 = cInvalidVector;
vector gGoal2 = cInvalidVector;
vector gGoal3 = cInvalidVector;
vector gGoal4 = cInvalidVector;
vector gGoal5 = cInvalidVector;
vector gGoal6 = cInvalidVector;
vector gGoal7 = cInvalidVector;
vector gGoal8 = cInvalidVector;
vector gGoal9 = cInvalidVector;
vector gGoal10 = cInvalidVector;
vector gGoal11 = cInvalidVector;
vector gGoal12 = cInvalidVector;
vector gGoal13 = cInvalidVector;
vector gGoal14 = cInvalidVector;
vector gGoal15 = cInvalidVector;
vector gGoal16 = cInvalidVector;
vector gGoal17 = cInvalidVector;
vector gGoal18 = cInvalidVector;
vector gGoal19 = cInvalidVector;
vector gGoal20 = cInvalidVector;
vector gGoal21 = cInvalidVector;
vector gGoal22 = cInvalidVector;
vector gGoal23 = cInvalidVector;
vector gGoal24 = cInvalidVector;
vector gGoal25 = cInvalidVector;
vector gGoal26 = cInvalidVector;
vector gGoal27 = cInvalidVector;
vector gGoal28 = cInvalidVector;
vector gGoal29 = cInvalidVector;
vector gGoal30 = cInvalidVector;
vector gGoal31 = cInvalidVector;
vector gGoal32 = cInvalidVector;
vector gGoal33 = cInvalidVector;
vector gGoal34 = cInvalidVector;
vector gGoal35 = cInvalidVector;
vector gGoal36 = cInvalidVector;
vector gGoal37 = cInvalidVector;
vector gGoal38 = cInvalidVector;
vector gGoal39 = cInvalidVector;
vector gGoal40 = cInvalidVector;
vector gGoal41 = cInvalidVector;
vector gGoal42 = cInvalidVector;
vector gGoal43 = cInvalidVector;
vector gGoal44 = cInvalidVector;
vector gGoal45 = cInvalidVector;
vector gGoal46 = cInvalidVector;
vector gGoal47 = cInvalidVector;
vector gGoal48 = cInvalidVector;
vector gGoal49 = cInvalidVector;
vector gGoal50 = cInvalidVector;
vector gGoal51 = cInvalidVector;
vector gGoal52 = cInvalidVector;
vector gGoal53 = cInvalidVector;
vector gGoal54 = cInvalidVector;
vector gGoal55 = cInvalidVector;
vector gGoal56 = cInvalidVector;
vector gGoal57 = cInvalidVector;
vector gGoal58 = cInvalidVector;
vector gGoal59 = cInvalidVector;
vector gGoal60 = cInvalidVector;
vector gGoal61 = cInvalidVector;
vector gGoal62 = cInvalidVector;
vector gGoal63 = cInvalidVector;
vector gGoal64 = cInvalidVector;
vector gGoal65 = cInvalidVector;
vector gGoal66 = cInvalidVector;
vector gGoal67 = cInvalidVector;
vector gGoal68 = cInvalidVector;
vector gGoal69 = cInvalidVector;
vector gGoal70 = cInvalidVector;
vector gGoal71 = cInvalidVector;
vector gGoal72 = cInvalidVector;
vector gGoal73 = cInvalidVector;
vector gGoal74 = cInvalidVector;
vector gGoal75 = cInvalidVector;
vector gGoal76 = cInvalidVector;
vector gGoal77 = cInvalidVector;
vector gGoal78 = cInvalidVector;
vector gGoal79 = cInvalidVector;
vector getGoal(int i = 0)
{
   if (i == 0) return(gGoal0);
   if (i == 1) return(gGoal1);
   if (i == 2) return(gGoal2);
   if (i == 3) return(gGoal3);
   if (i == 4) return(gGoal4);
   if (i == 5) return(gGoal5);
   if (i == 6) return(gGoal6);
   if (i == 7) return(gGoal7);
   if (i == 8) return(gGoal8);
   if (i == 9) return(gGoal9);
   if (i == 10) return(gGoal10);
   if (i == 11) return(gGoal11);
   if (i == 12) return(gGoal12);
   if (i == 13) return(gGoal13);
   if (i == 14) return(gGoal14);
   if (i == 15) return(gGoal15);
   if (i == 16) return(gGoal16);
   if (i == 17) return(gGoal17);
   if (i == 18) return(gGoal18);
   if (i == 19) return(gGoal19);
   if (i == 20) return(gGoal20);
   if (i == 21) return(gGoal21);
   if (i == 22) return(gGoal22);
   if (i == 23) return(gGoal23);
   if (i == 24) return(gGoal24);
   if (i == 25) return(gGoal25);
   if (i == 26) return(gGoal26);
   if (i == 27) return(gGoal27);
   if (i == 28) return(gGoal28);
   if (i == 29) return(gGoal29);
   if (i == 30) return(gGoal30);
   if (i == 31) return(gGoal31);
   if (i == 32) return(gGoal32);
   if (i == 33) return(gGoal33);
   if (i == 34) return(gGoal34);
   if (i == 35) return(gGoal35);
   if (i == 36) return(gGoal36);
   if (i == 37) return(gGoal37);
   if (i == 38) return(gGoal38);
   if (i == 39) return(gGoal39);
   if (i == 40) return(gGoal40);
   if (i == 41) return(gGoal41);
   if (i == 42) return(gGoal42);
   if (i == 43) return(gGoal43);
   if (i == 44) return(gGoal44);
   if (i == 45) return(gGoal45);
   if (i == 46) return(gGoal46);
   if (i == 47) return(gGoal47);
   if (i == 48) return(gGoal48);
   if (i == 49) return(gGoal49);
   if (i == 50) return(gGoal50);
   if (i == 51) return(gGoal51);
   if (i == 52) return(gGoal52);
   if (i == 53) return(gGoal53);
   if (i == 54) return(gGoal54);
   if (i == 55) return(gGoal55);
   if (i == 56) return(gGoal56);
   if (i == 57) return(gGoal57);
   if (i == 58) return(gGoal58);
   if (i == 59) return(gGoal59);
   if (i == 60) return(gGoal60);
   if (i == 61) return(gGoal61);
   if (i == 62) return(gGoal62);
   if (i == 63) return(gGoal63);
   if (i == 64) return(gGoal64);
   if (i == 65) return(gGoal65);
   if (i == 66) return(gGoal66);
   if (i == 67) return(gGoal67);
   if (i == 68) return(gGoal68);
   if (i == 69) return(gGoal69);
   if (i == 70) return(gGoal70);
   if (i == 71) return(gGoal71);
   if (i == 72) return(gGoal72);
   if (i == 73) return(gGoal73);
   if (i == 74) return(gGoal74);
   if (i == 75) return(gGoal75);
   if (i == 76) return(gGoal76);
   if (i == 77) return(gGoal77);
   if (i == 78) return(gGoal78);
   if (i == 79) return(gGoal79);
   return(cInvalidVector);
}
void setGoal(int i = 0, vector v = cInvalidVector)
{
   if (i == 0) gGoal0 = v;
   if (i == 1) gGoal1 = v;
   if (i == 2) gGoal2 = v;
   if (i == 3) gGoal3 = v;
   if (i == 4) gGoal4 = v;
   if (i == 5) gGoal5 = v;
   if (i == 6) gGoal6 = v;
   if (i == 7) gGoal7 = v;
   if (i == 8) gGoal8 = v;
   if (i == 9) gGoal9 = v;
   if (i == 10) gGoal10 = v;
   if (i == 11) gGoal11 = v;
   if (i == 12) gGoal12 = v;
   if (i == 13) gGoal13 = v;
   if (i == 14) gGoal14 = v;
   if (i == 15) gGoal15 = v;
   if (i == 16) gGoal16 = v;
   if (i == 17) gGoal17 = v;
   if (i == 18) gGoal18 = v;
   if (i == 19) gGoal19 = v;
   if (i == 20) gGoal20 = v;
   if (i == 21) gGoal21 = v;
   if (i == 22) gGoal22 = v;
   if (i == 23) gGoal23 = v;
   if (i == 24) gGoal24 = v;
   if (i == 25) gGoal25 = v;
   if (i == 26) gGoal26 = v;
   if (i == 27) gGoal27 = v;
   if (i == 28) gGoal28 = v;
   if (i == 29) gGoal29 = v;
   if (i == 30) gGoal30 = v;
   if (i == 31) gGoal31 = v;
   if (i == 32) gGoal32 = v;
   if (i == 33) gGoal33 = v;
   if (i == 34) gGoal34 = v;
   if (i == 35) gGoal35 = v;
   if (i == 36) gGoal36 = v;
   if (i == 37) gGoal37 = v;
   if (i == 38) gGoal38 = v;
   if (i == 39) gGoal39 = v;
   if (i == 40) gGoal40 = v;
   if (i == 41) gGoal41 = v;
   if (i == 42) gGoal42 = v;
   if (i == 43) gGoal43 = v;
   if (i == 44) gGoal44 = v;
   if (i == 45) gGoal45 = v;
   if (i == 46) gGoal46 = v;
   if (i == 47) gGoal47 = v;
   if (i == 48) gGoal48 = v;
   if (i == 49) gGoal49 = v;
   if (i == 50) gGoal50 = v;
   if (i == 51) gGoal51 = v;
   if (i == 52) gGoal52 = v;
   if (i == 53) gGoal53 = v;
   if (i == 54) gGoal54 = v;
   if (i == 55) gGoal55 = v;
   if (i == 56) gGoal56 = v;
   if (i == 57) gGoal57 = v;
   if (i == 58) gGoal58 = v;
   if (i == 59) gGoal59 = v;
   if (i == 60) gGoal60 = v;
   if (i == 61) gGoal61 = v;
   if (i == 62) gGoal62 = v;
   if (i == 63) gGoal63 = v;
   if (i == 64) gGoal64 = v;
   if (i == 65) gGoal65 = v;
   if (i == 66) gGoal66 = v;
   if (i == 67) gGoal67 = v;
   if (i == 68) gGoal68 = v;
   if (i == 69) gGoal69 = v;
   if (i == 70) gGoal70 = v;
   if (i == 71) gGoal71 = v;
   if (i == 72) gGoal72 = v;
   if (i == 73) gGoal73 = v;
   if (i == 74) gGoal74 = v;
   if (i == 75) gGoal75 = v;
   if (i == 76) gGoal76 = v;
   if (i == 77) gGoal77 = v;
   if (i == 78) gGoal78 = v;
   if (i == 79) gGoal79 = v;
}
vector gBack0 = cInvalidVector;
vector gBack1 = cInvalidVector;
vector gBack2 = cInvalidVector;
vector gBack3 = cInvalidVector;
vector gBack4 = cInvalidVector;
vector gBack5 = cInvalidVector;
vector gBack6 = cInvalidVector;
vector gBack7 = cInvalidVector;
vector gBack8 = cInvalidVector;
vector gBack9 = cInvalidVector;
vector gBack10 = cInvalidVector;
vector gBack11 = cInvalidVector;
vector getBack(int i = 0)
{
   if (i == 0) return(gBack0);
   if (i == 1) return(gBack1);
   if (i == 2) return(gBack2);
   if (i == 3) return(gBack3);
   if (i == 4) return(gBack4);
   if (i == 5) return(gBack5);
   if (i == 6) return(gBack6);
   if (i == 7) return(gBack7);
   if (i == 8) return(gBack8);
   if (i == 9) return(gBack9);
   if (i == 10) return(gBack10);
   if (i == 11) return(gBack11);
   return(cInvalidVector);
}
void setBack(int i = 0, vector v = cInvalidVector)
{
   if (i == 0) gBack0 = v;
   if (i == 1) gBack1 = v;
   if (i == 2) gBack2 = v;
   if (i == 3) gBack3 = v;
   if (i == 4) gBack4 = v;
   if (i == 5) gBack5 = v;
   if (i == 6) gBack6 = v;
   if (i == 7) gBack7 = v;
   if (i == 8) gBack8 = v;
   if (i == 9) gBack9 = v;
   if (i == 10) gBack10 = v;
   if (i == 11) gBack11 = v;
}
vector gJoint0 = cInvalidVector;
vector gJoint1 = cInvalidVector;
vector gJoint2 = cInvalidVector;
vector gJoint3 = cInvalidVector;
vector gJoint4 = cInvalidVector;
vector gJoint5 = cInvalidVector;
vector gJoint6 = cInvalidVector;
vector gJoint7 = cInvalidVector;
vector gJoint8 = cInvalidVector;
vector gJoint9 = cInvalidVector;
vector gJoint10 = cInvalidVector;
vector gJoint11 = cInvalidVector;
vector getJoint(int i = 0)
{
   if (i == 0) return(gJoint0);
   if (i == 1) return(gJoint1);
   if (i == 2) return(gJoint2);
   if (i == 3) return(gJoint3);
   if (i == 4) return(gJoint4);
   if (i == 5) return(gJoint5);
   if (i == 6) return(gJoint6);
   if (i == 7) return(gJoint7);
   if (i == 8) return(gJoint8);
   if (i == 9) return(gJoint9);
   if (i == 10) return(gJoint10);
   if (i == 11) return(gJoint11);
   return(cInvalidVector);
}
void setJoint(int i = 0, vector v = cInvalidVector)
{
   if (i == 0) gJoint0 = v;
   if (i == 1) gJoint1 = v;
   if (i == 2) gJoint2 = v;
   if (i == 3) gJoint3 = v;
   if (i == 4) gJoint4 = v;
   if (i == 5) gJoint5 = v;
   if (i == 6) gJoint6 = v;
   if (i == 7) gJoint7 = v;
   if (i == 8) gJoint8 = v;
   if (i == 9) gJoint9 = v;
   if (i == 10) gJoint10 = v;
   if (i == 11) gJoint11 = v;
}
vector gNose0 = cInvalidVector;
vector gNose1 = cInvalidVector;
vector gNose2 = cInvalidVector;
vector gNose3 = cInvalidVector;
vector gNose4 = cInvalidVector;
vector gNose5 = cInvalidVector;
vector gNose6 = cInvalidVector;
vector gNose7 = cInvalidVector;
vector gNose8 = cInvalidVector;
vector gNose9 = cInvalidVector;
vector gNose10 = cInvalidVector;
vector gNose11 = cInvalidVector;
vector getNose(int i = 0)
{
   if (i == 0) return(gNose0);
   if (i == 1) return(gNose1);
   if (i == 2) return(gNose2);
   if (i == 3) return(gNose3);
   if (i == 4) return(gNose4);
   if (i == 5) return(gNose5);
   if (i == 6) return(gNose6);
   if (i == 7) return(gNose7);
   if (i == 8) return(gNose8);
   if (i == 9) return(gNose9);
   if (i == 10) return(gNose10);
   if (i == 11) return(gNose11);
   return(cInvalidVector);
}
void setNose(int i = 0, vector v = cInvalidVector)
{
   if (i == 0) gNose0 = v;
   if (i == 1) gNose1 = v;
   if (i == 2) gNose2 = v;
   if (i == 3) gNose3 = v;
   if (i == 4) gNose4 = v;
   if (i == 5) gNose5 = v;
   if (i == 6) gNose6 = v;
   if (i == 7) gNose7 = v;
   if (i == 8) gNose8 = v;
   if (i == 9) gNose9 = v;
   if (i == 10) gNose10 = v;
   if (i == 11) gNose11 = v;
}
bool gFar = false;                            // whether the vehicle's places from 6 to 10 seconds on are known
vector gTo = cInvalidVector;                  // what tryTo() found
float gPace = 0.0;
bool onMap(bool pavement = false, vector p = cInvalidVector)
{
   float x = (0.0 - xsVectorGetX(p)) / 0.615157 - -171.0;
   float z = (0.0 - xsVectorGetZ(p)) / 0.615157 - -20.0;
   if ((x < 0.0) || (z < 0.0) || (x >= 221.0) || (z >= 136.0)) return(false);
   int column = x;
   int row = z;
   int word = column / 29;
   int bit = column - word * 29;
   int n = 0;
   if (pavement) n = pavedRow(row * 8 + word);
   if (pavement == false) n = groundRow(row * 8 + word);
   if (n == 0) return(false);
   if (bit >= 16)
   {
      n = n / 65536;
      bit = bit - 16;
   }
   if (bit >= 8)
   {
      n = n / 256;
      bit = bit - 8;
   }
   if (bit >= 4)
   {
      n = n / 16;
      bit = bit - 4;
   }
   if (bit >= 2)
   {
      n = n / 4;
      bit = bit - 2;
   }
   if (bit >= 1) n = n / 2;
   int half = n / 2;
   if (n - half * 2 == 1) return(true);
   return(false);
}
void pose(int v = 0, int i = 0)               // where the vehicle is i seconds from now
{
   float t = gNow + i;
   while (t >= 300.0) t = t - 300.0;
   int k = t;
   float part = t - k;
   int k1 = k + 1;
   if (k1 >= 300) k1 = 0;
   vector a = nose(v, k);
   vector b = nose(v, k1);
   setNose(i, xsVectorSet(0.0, -1.0, 0.0));
   if ((xsVectorGetY(a) < 0.0) || (xsVectorGetY(b) < 0.0)) return;
   vector h = a + (b - a) * part;
   a = tail(v, k);
   b = tail(v, k1);
   vector s = a + (b - a) * part;
   float bend = xsVectorGetY(s);
   float along = longOf(v) - bend * bend / (2.0 * longOf(v));
   vector ahead = xsVectorNormalize(xsVectorSet(xsVectorGetX(h) - xsVectorGetX(s), 0.0, xsVectorGetZ(h) - xsVectorGetZ(s)));
   setNose(i, xsVectorSet(xsVectorGetX(h), 0.0, xsVectorGetZ(h)));
   setBack(i, xsVectorSet(xsVectorGetX(s), 0.0, xsVectorGetZ(s)));
   setJoint(i, xsVectorSet(xsVectorGetX(s) + xsVectorGetX(ahead) * along - xsVectorGetZ(ahead) * bend, 0.0, xsVectorGetZ(s) + xsVectorGetZ(ahead) * along + xsVectorGetX(ahead) * bend));
}
float gapAt(vector p = cInvalidVector, float t = 0.0)    // how far p is from the vehicle, t seconds from now
{
   int i = t;
   vector h = getNose(i);
   if (xsVectorGetY(h) < 0.0) return(100.0);
   vector b = getBack(i);
   vector j = getJoint(i);
   if (t - i > 0.25)
   {
      vector h1 = getNose(i + 1);
      if (xsVectorGetY(h1) < 0.0) return(100.0);
      h = (h + h1) * 0.5;
      b = (b + getBack(i + 1)) * 0.5;
      j = (j + getJoint(i + 1)) * 0.5;
   }
   gNear = 1000.0;
   near(p, b, j);
   near(p, j, h);
   return(gNear);
}
bool clearWay(vector p = cInvalidVector, vector d = cInvalidVector, float pace = 0.0, float stop = 0.0, float need = 0.0)    // from p along d until `stop`, and there up to 5 seconds
{
   int j = 0;
   float t = 0.0;
   float m = 0.0;
   for (j = 0; < 11)
   {
      t = 0.5 * j;
      m = t;
      if (m > stop) m = stop;
      m = m * pace;
      if (gapAt(p + d * m, t) <= need) return(false);
   }
   return(true);
}
bool tryTo(vector p = cInvalidVector, vector d = cInvalidVector, float far = 0.0, float pace = 1.0, bool pavement = false, float need = 0.0)
{
   vector e = p + d * far;
   if (onMap(pavement, e) == false) return(false);
   if (clearWay(p, d, pace, far / pace, need) == false) return(false);
   gTo = e;
   gPace = pace;
   return(true);
}
vector fan(vector f = cInvalidVector, vector s = cInvalidVector, int i = 0)    // to the sides first, then aslant, then back
{
   if (i == 0) return(s);
   if (i == 1) return(s * -1.0);
   if (i == 2) return((s - f) * 0.7071);
   if (i == 3) return((s + f) * -0.7071);
   if (i == 4) return((s + f) * 0.7071);
   if (i == 5) return((f - s) * 0.7071);
   return(f * -1.0);
}
// what a walker at p does: 1 waits on the way and then goes on, 2 goes across, 3 goes to the side and waits, 0 nothing to be done
int decide(vector p = cInvalidVector, vector d = cInvalidVector, float pace = 0.0, vector lane = cInvalidVector, float side = 1.0, float own = 1.8, float need = 0.0)
{
   int j = 0;
   int i = 0;
   float t = 0.0;
   float far = 0.0;
   float first = 0.0;
   float good = -1.0;
   bool found = false;
   vector s = cInvalidVector;
   vector e = cInvalidVector;
   if (pace > 0.0)
   {
      for (j = 0; < 9)                         // when it would be upon them
      {
         if (found == false)
         {
            first = 0.5 * j;
            if (gapAt(p + d * (pace * first), first) <= need) found = true;
         }
      }
      found = false;
      for (j = 0; < 17)
      {
         t = first - 0.25 * j;
         if ((found == false) && (t >= 0.0))
         {
            if (clearWay(p, d, pace, t, need))
            {
               if (good < 0.0) good = t;
               if (onMap(true, p + d * (pace * t)))
               {
                  found = true;
                  good = t;
               }
            }
         }
      }
      if (found)
      {
         t = good - 0.15 * hcRandInt(4);        // a little back from the edge, each at their own distance
         if (t > 0.0)
         {
            if (onMap(true, p + d * (pace * t))) good = t;
         }
         gTo = p + d * (pace * good);
         gPace = pace;
         return(1);
      }
      for (i = 0; < 2)
      {
         t = pace;
         if (i == 1) t = 2.522;
         found = false;                        // the end of the ground
         for (j = 1; < 15)
         {
            far = 0.615 * j;
            if (found == false)
            {
               if (onMap(false, p + d * far) == false) found = true;
            }
            if (found == false)
            {
               if (tryTo(p, d, far, t, false, need))
               {
                  if (j >= 11) return(2);
                  if (onMap(true, gTo)) return(2);
                  if ((j >= 6) && (hcRandInt(2) == 0)) return(2);
               }
            }
         }
      }
      if (good >= 0.0)
      {
         s = xsVectorSet(0.0 - xsVectorGetZ(d), 0.0, xsVectorGetX(d));
         for (j = 1; < 7)
         {
            far = 0.615 * j;
            for (i = 0; < 7)
            {
               e = fan(d, s, i);
               if (tryTo(p, e, far, own, true, need))
               {
                  far = far + 0.185 * hcRandInt(4);
                  if (onMap(true, p + e * far)) gTo = p + e * far;
                  return(3);
               }
            }
         }
         gTo = p + d * (pace * good);
         gPace = pace;
         return(1);
      }
   }
   s = xsVectorSet(0.0 - xsVectorGetZ(lane) * side, 0.0, xsVectorGetX(lane) * side);
   bool want = true;
   int turn = 0;
   int ends = 9;
   for (turn = 0; < 4)                         // the pavement at their own pace and faster; then only out of the way
   {
      want = turn < 2;
      if (turn == 2) ends = 7;
      t = own;
      if ((turn == 1) || (turn == 3)) t = 2.522;
      for (j = 1; < ends)
      {
         far = 0.615 * j;
         for (i = 0; < 6)
         {
            e = fan(lane, s, i);
            if (tryTo(p, e, far, t, want, need))
            {
               far = far + 0.185 * hcRandInt(4);
               if (onMap(want, p + e * far)) gTo = p + e * far;
               return(3);
            }
         }
      }
   }
   for (i = 0; < 2)                            // too late for all that: away from it
   {
      e = p + fan(lane, s, i) * 1.845;
      if (onMap(false, e))
      {
         gTo = e;
         gPace = 2.707;
         return(3);
      }
   }
   return(0);
}
void look(int v = 0)                          // who has the vehicle in their way within some seconds lets it pass
{
   int i = 0;
   int w = 0;
   int j = 0;
   for (i = 0; < 6) pose(v, i);
   if (xsVectorGetY(getNose(0)) < 0.0) return;
   gFar = false;
   int many = 0;
   int who = -1;
   int does = 0;
   int looks = 0;
   bool busy = false;
   bool hit = false;
   float clear = roomOf(v);
   float need = 0.0;
   float pace = 0.0;
   float stop = 0.0;
   float ahead = 0.0;
   float t = 0.0;
   float m = 0.0;
   float side = 1.0;
   float own = 1.8;
   float wait = 0.0;
   vector at = cInvalidVector;
   vector d = cInvalidVector;
   vector lane = cInvalidVector;
   vector on = cInvalidVector;
   for (w = 0; < 5)
   {
      many = hcGetNumberUnitsWithAI(walkers(w));
      for (i = 0; < many)
      {
         who = hcGetUnitWithAI(walkers(w), i);
         if ((who >= 0) && (who < 80))
         {
            at = hcUnitGetPosition(who);
            at = xsVectorSet(xsVectorGetX(at), 0.0, xsVectorGetZ(at));
            busy = gAge < getAside(who);
            if (busy)                         // they already let one pass: where they go, and there until it is over
            {
               d = getGoal(who);
               pace = xsVectorGetY(d);
               d = xsVectorSet(xsVectorGetX(d) - xsVectorGetX(at), 0.0, xsVectorGetZ(d) - xsVectorGetZ(at));
               stop = xsVectorLength(d) / pace;
               if (stop > 0.05) d = xsVectorNormalize(d);
               ahead = 3.0;
               if (getPusher(who) == v) ahead = 1.5;
               need = clear + 0.062;
            }
            else
            {
               d = getSpeed(who);
               pace = xsVectorLength(d);
               stop = 100.0;
               if ((pace > 0.492) && (pace < 5.536))
               {
                  d = xsVectorNormalize(d);
                  if (pace > 2.215) pace = 2.215;
               }
               else
               {
                  d = xsVectorSet(0.0, 0.0, 0.0);
                  pace = 0.0;
               }
               j = who * 7;
               ahead = 3.0 + 0.5 * (j - (j / 5) * 5);       // some see it sooner than others
               need = clear + 0.129;
            }
            gNear = 1000.0;
            near(at, getBack(0), getJoint(0));
            near(at, getJoint(0), getNose(0));
            if (xsVectorGetY(getNose(1)) >= 0.0) near(at, getNose(0), getNose(1));
            if (xsVectorGetY(getNose(3)) >= 0.0) near(at, getNose(1), getNose(3));
            if (xsVectorGetY(getNose(5)) >= 0.0) near(at, getNose(3), getNose(5));
            if (gNear <= need + pace * ahead)
            {
               lane = gWay;
               side = 1.0;
               if (xsVectorGetX(gWay) * (xsVectorGetZ(at) - xsVectorGetZ(gPoint)) - xsVectorGetZ(gWay) * (xsVectorGetX(at) - xsVectorGetX(gPoint)) < 0.0) side = -1.0;
               hit = false;
               looks = ahead * 2.0 + 1.0;
               for (j = 0; < looks)
               {
                  if (hit == false)
                  {
                     t = 0.5 * j;
                     m = t;
                     if (m > stop) m = stop;
                     m = m * pace;
                     if (gapAt(at + d * m, t) <= need) hit = true;
                  }
               }
               if (hit)
               {
                  need = clear + 0.215;
                  own = 1.802 + 0.203 * (who - (who / 3) * 3);
                  if (busy) pace = 0.0;
                  does = decide(at, d, pace, lane, side, own, need);
                  if (does > 0)
                  {
                     if (gFar == false)
                     {
                        for (j = 6; < 11) pose(v, j);
                        gFar = true;
                     }
                     m = xsVectorLength(gTo - at);
                     wait = 0.0;
                     if (does != 2)
                     {
                        for (j = 0; < 20)
                        {
                           t = 0.5 * j;
                           if (gapAt(gTo, t) < clear + 1.353) wait = t;
                        }
                        wait = wait - m / gPace;
                        if (wait < 0.4) wait = 0.4;
                        wait = wait + 0.1 * hcRandInt(15);
                     }
                     setGoal(who, xsVectorSet(xsVectorGetX(gTo), gPace, xsVectorGetZ(gTo)));
                     setAside(who, gAge + m / gPace + wait);
                     setPusher(who, v);
                     hit = false;                               // whether the order to move stands before the ones that follow
                     if (m > 0.1) hit = hcUnitMoveToPos(who, -1, xsVectorSet(xsVectorGetX(gTo), xsVectorGetY(hcUnitGetPosition(who)), xsVectorGetZ(gTo)), gPace, 0.1, false);
                     if (does == 3)
                     {
                        j = hcRandInt(5);                       // they look at it, or over the street, or just stand
                        if (j < 3) hcUnitTurn(who, xsVectorNormalize(getNose(0) - gTo), 240.0, hit);
                        if (j == 3) hcUnitTurn(who, xsVectorSet(xsVectorGetZ(lane) * side, 0.0, 0.0 - xsVectorGetX(lane) * side), 240.0, hit);
                        if (j < 4) hit = true;
                     }
                     if (wait > 0.0) hcUnitWait(who, wait, hit);
                     if ((does == 1) && (w != 4))      // and on, over the street
                     {
                        hit = false;
                        for (j = 4; < 16)
                        {
                           if (hit == false)
                           {
                              on = gTo + d * (0.615 * j);
                              if ((j > 4) && onMap(true, on)) hit = true;
                           }
                        }
                        if (onMap(false, on)) hcUnitMoveToPos(who, -1, xsVectorSet(xsVectorGetX(on), xsVectorGetY(hcUnitGetPosition(who)), xsVectorGetZ(on)), own, 0.3, true);
                     }
                     if (w == 4)              // a shipment's: then on to the ship (512: cWaypointMaskShipmentEnd, a name only a unit's script has)
                     {
                        hcUnitMoveToWPID(who, -1, hcGetRandomWPID(512), 0.0, 0.2, true);
                        hcUnitExit(who, true);
                     }
                  }
               }
            }
         }
      }
   }
}
void paces()                                  // how each walker moves: from where they were a quarter of a second ago
{
   int w = 0;
   int i = 0;
   int many = 0;
   int who = -1;
   vector at = cInvalidVector;
   for (w = 0; < 5)
   {
      many = hcGetNumberUnitsWithAI(walkers(w));
      for (i = 0; < many)
      {
         who = hcGetUnitWithAI(walkers(w), i);
         at = hcUnitGetPosition(who);
         at = xsVectorSet(xsVectorGetX(at), 0.0, xsVectorGetZ(at));
         setSpeed(who, (at - getWas(who)) * 4.0);
         setWas(who, at);
      }
   }
}
rule people active highFrequency
{
   if (gTicker < 0) return;
   if (hcUnitGetActionType(gTicker) == cWaits)
   {
      gTicking = true;
   }
   else
   {
      if (gTicking)
      {
         gTicking = false;
         gNow = gNow + 0.25;
         gAge = gAge + 0.25;
         if (gNow >= 300.0) gNow = gNow - 300.0;
         hcUnitWait(gTicker, 0.25, false);
         if (gLook >= 5) gLook = -1;       // when all have been looked at
         paces();
      }
   }
   if (gLook >= 5) return;                 // four times a second, a vehicle a frame
   gLook = gLook + 1;
   if (runs(gLook) == false) return;
   if ((gLook == 4) && (gCab == false)) return;
   if ((gLook == 3) && (gLacquered == false)) return;
   look(gLook);
}
rule unlocks active minInterval 1 maxInterval 1
{
   if (gTicker < 0) return;
   bool on = hcGetNumberUnitsWithAI("western_electric") > 0;
   if (on != gModern)
   {
      gModern = on;
      stand(6, on);
      stand(5, on == false);
      hcUnitSetVisible(gWires, on);
   }
   on = hcGetNumberUnitsWithAI("western_hansom") > 0;
   if (on != gCab)
   {
      gCab = on;
      stand(4, on);
   }
   on = hcGetNumberUnitsWithAI("western_brougham") > 0;
   if (on != gLacquered)
   {
      gLacquered = on;
      stand(3, on);
   }
}
void gameOver(int gameOverState = -1)        // as in the game's own script of a city
{
}
void main(void)
{
   hcSetXSHandler("gameOver", cXSHCGameOverHandler);
   hcPopulateHomeCity();
   gHere = hcGetNearestWPID(xsVectorSet(0.0, 0.0, 0.0));
   gAway = gHere;
   int tries = 0;
   for (tries = 0; < 99)                      // the other guard place (64: cWaypointMaskGuardArea, a name only a unit's script has)
   {
      if (gAway == gHere) gAway = hcGetRandomWPID(64);
   }
   setUnit(1, hcUnitCreateUsingPos(-1, "homecity\\WoL\\Spanish\\madrid_brougham_black.xml", "western_vehicle", xsVectorSet(0.0, 0.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), true));
   setUnit(3, hcUnitCreateUsingPos(-1, "homecity\\WoL\\Spanish\\madrid_brougham_wood.xml", "western_vehicle", xsVectorSet(0.0, -1000.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), true));
   setUnit(4, hcUnitCreateUsingPos(-1, "homecity\\WoL\\Spanish\\madrid_hansom.xml", "western_vehicle", xsVectorSet(0.0, -1000.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), true));
   setUnit(5, hcUnitCreateUsingPos(-1, "homecity\\WoL\\Spanish\\madrid_tram_horse.xml", "western_vehicle", xsVectorSet(0.0, 0.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), true));
   setUnit(6, hcUnitCreateUsingPos(-1, "homecity\\WoL\\Spanish\\madrid_tram_electric.xml", "western_vehicle", xsVectorSet(0.0, -1000.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), true));
   gWires = hcUnitCreateUsingPos(-1, "homecity\\WoL\\Spanish\\madrid_tram_wires.xml", "western_vehicle", xsVectorSet(0.0, 0.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), false);
   int v = 0;
   for (v = 0; < 6)
   {
      if (runs(v))
      {
         setKeeper(v, hcUnitCreateUsingPos(-1, "homecity\\WoL\\western\\western_coachman.xml", "western_vehicle", xsVectorSet(0.0, -50.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), false));
         setRound(v, hcUnitCreateUsingPos(-1, "homecity\\WoL\\western\\western_coachman.xml", "western_vehicle", xsVectorSet(0.0, -50.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), false));
         hcUnitWait(getRound(v), tickOf(v), false);
         play(v, firstOf(v));
      }
   }
   gTicker = hcUnitCreateUsingPos(-1, "homecity\\WoL\\western\\western_coachman.xml", "western_vehicle", xsVectorSet(0.0, -50.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), false);
   hcUnitWait(gTicker, 0.25, false);
}
