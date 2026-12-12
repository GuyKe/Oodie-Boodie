#pragma once
// Headless checks of the cave map: loading, triangle collision against brute force, spawn, locomotion on the mesh.
int runMapTest();

// Dev aid: prints an ASCII plan of the map (free floor '.', walls '#', outside ' ', spawn 'S').
// OODIE_PLAN="x0,z0,x1,z1,step" picks the window (default: the whole map at 1 m).
int runMapPlan();
