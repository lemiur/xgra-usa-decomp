// names.h -- constants and macros that no debug record has
//
// Written by hand. The first part has the names of the original, from the texts of the prototype's asserts. This release has none of these texts, so
// a name stands here only where this release uses its value. The second part has names of ours, for numbers whose meaning the functions that take
// them, a table or a text of the game shows; each group says which. The headers that they all stood in aren't known.

#ifndef HH_NAMES_H
#define HH_NAMES_H

// The original's names

#define TRUE 1
#define FALSE 0

// Libraries
#define MEM_SIZE_CONTEXT 32                                // sizeof(sMemContext)
#define MEM_POOL_MIN_SIZE 48                               // a header, and sizeof(sMemFreeBlock), 24, up to the next multiple of 16
#define RES_MAX_PATH 256
#define RES_INDEX_NOT_LOADED 1                             // two flags in the lowest bits of a resource's address
#define RES_INDEX_NOT_CONSTRUCTED 2
#define SCRIPT_MAX_STACK_SIZE 40
#define LANGUAGE_ENGLISH 0
#define LANGUAGE_JAPANESE 5                                // the prototype has 4; MBSToUnicodeChar compares with 5 in this release
#define CONSOLE_MAGIC 3787
#define CONSOLE_CHAR_BLOCK_SIZE 512                        // a third of it is 170, and Console.c allocates 512
#define MEMCARD_MAX_CARDS 1
#define MAX_CONTROL_ATXS 255
#define SHADOW_MAX_VERTS 256
#define SPLINE_ANIM_FLAGS_PAUSED 2

// Controllers. Sony's libpad and Logitech's library have the names in capitals and small letters
#define PAD_MAX_PADS 4
#define PS2_TYPE_ANALOGUE 7
#define InfoModeCurExID 2
#define USBKB_OK 0
#define LG_SUCCESS 0
#define LG_NEW_EFFECTID 0
#define LGERR_DEVICE_LOST 0x80000006
#define LGASYNC_MODE_NOWAIT 1

// The game
#define AI_MAX_AINODE_BRANCHES 10
#define BIKE_LOD_HIGH 2
#define LIGHTING_MAX_DYNAMIC_LIGHTS 100
#define VEFFECT_POOL_MAX 2000                              // 480 in the prototype, which makes both pools of VeffectInit with that number
#define WEAPONSUB_CONTROL_PARENT 0
#define WEAPONSUB_CONTROL_AUTONOMOUS 1

// Our names

// The weapons and power-ups that a bike carries, a weapon's type, and the weapon that last hit a bike. From the texts of ItemsDebugName
#define ITEM_NONE (-1)
#define WEAPON_CANNON1 0
#define WEAPON_CANNON2 1
#define WEAPON_CANNON3 2
#define WEAPON_ROCKET1 3
#define WEAPON_ROCKET2 4
#define WEAPON_ROCKET3 5
#define WEAPON_BOMB1 6
#define WEAPON_BOMB2 7
#define WEAPON_BOMB3 8
#define WEAPON_ELECTRICAL1 9
#define WEAPON_ELECTRICAL2 10
#define WEAPON_ELECTRICAL3 11
#define WEAPON_ENERGY1 12
#define WEAPON_ENERGY2 13
#define WEAPON_ENERGY3 14
#define WEAPON_DEATHSTRIKE 15                              // from here on they are secondary
#define WEAPON_ROBOHUNTER 16
#define WEAPON_LEECH 17
#define WEAPON_RAPIER 18
#define WEAPON_SMOKEBURST 19
#define WEAPON_MINES 20
#define WEAPON_NUKE 21
#define ITEM_FULLSHIELD 22                                 // from here on they are no weapons
#define ITEM_SPEEDINCREASE 23
#define ITEM_DOUBLEHIT 24
#define ITEM_QUAD 25
#define ITEM_PREDATOR 26
#define ITEM_INVINCIBLE 27
#define ITEM_FULLWEAPON 28
#define WEAPON_LEV_GUNTURRET 22                            // as a weapon's type: a turret of the level, which no bike carries

// The kinds of shot, from the functions that WeaponSubAdd gives them
#define WEAPONSUB_BULLET 0
#define WEAPONSUB_BOMB 1
#define WEAPONSUB_RAPIER 2
#define WEAPONSUB_HEATSEEK 3
#define WEAPONSUB_ROCKET 4
#define WEAPONSUB_MINE 5
#define WEAPONSUB_ROBO 6
#define WEAPONSUB_ROBOBULLET 7

// What a rocket aims at, and what an electrical weapon has struck, from the type of the target's pointer
#define WEAPON_LOCK_SCENERY 0
#define WEAPON_LOCK_OBJECT 1
#define WEAPON_LOCK_TURRET 2
#define WEAPON_LOCK_BIKE 3
#define WEAPON_STRUCK_TURRET 0
#define WEAPON_STRUCK_BIKE 1
#define WEAPON_STRUCK_SCENERY 2

// Objects of a level, from the functions of ObjectAdd, ObjectUpdate and ObjectAffectBike. The three OBJECT_COL ones are targets on spline animations,
// and named after what a hit does to them
#define OBJECT_BIKE_MAIN 0
#define OBJECT_BIKE_SMALL 1
#define OBJECT_ADVERT_SIDE 2
#define OBJECT_ADVERT_TOP 3
#define OBJECT_OILPATCH 4
#define OBJECT_OILCOL 5
#define OBJECT_OILFIRE 6
#define OBJECT_FIRE 7
#define OBJECT_COL_KNOCKED_OUT 10
#define OBJECT_COL_REMOVED 11
#define OBJECT_COL_SHOT_DOWN 12
#define OBJECT_METEOR 13

// Visual effects, from the functions that VeffectRenderSub calls for them
#define VEFFECT_RAIN_SNOW 3
#define VEFFECT_SPRITE 4
#define VEFFECT_SPRITE_CHAIN 5
#define VEFFECT_SPRITE_MULTI 6
#define VEFFECT_ENGINE_GLOWS 7
#define VEFFECT_ENGINE_CONES 8
#define VEFFECT_SPRITE_ANIM 12
#define VEFFECT_ENGINE_TRAILS 14
#define VEFFECT_GLOW_SPRITE 15
#define VEFFECT_LASER_BEAM 16
#define VEFFECT_3D_GLOW 17
#define VEFFECT_ELECTRIC_ARC 18
#define VEFFECT_FLARE 19
#define VEFFECT_SPECIAL_TRAIL 22
#define VEFFECT_SHOCK_WAVE 23
#define VEFFECT_BULLET_TRACE 24
#define VEFFECT_RING_SHOCK_WAVE 25
#define VEFFECT_SPOT_LIGHT 26
#define VEFFECT_ORBIT 27
#define VEFFECT_LEECH 28
#define VEFFECT_DEATH_STRIKE 29
#define VEFFECT_RAPIER 30
#define VEFFECT_SPECIAL_AD_ELECTRIC 32
#define VEFFECT_VPT 33
#define VEFFECT_BLOBSPLASH 34
#define VEFFECT_FLARE_SIMPLE 35

// What an effect follows, from the type that VeffectUpdate gives the pointer
#define VEFFECT_PARENT_CYCLE 0
#define VEFFECT_PARENT_WEAPON 1
#define VEFFECT_PARENT_WEAPONSUB 2
#define VEFFECT_PARENT_POS 4                               // only a position
#define VEFFECT_PARENT_CAMERA 5
#define VEFFECT_PARENT_SPLINEANIM 6
#define VEFFECT_PARENT_OBJECT 7
#define VEFFECT_PARENT_ANIM 8
#define VEFFECT_PARENT_DESTRUCT 9

// The flags of VeffectAdd, which the effect's particle systems get too
#define VEFFECT_FLAG_FEWER_FAR 1                           // fewer particles where the camera is far
#define VEFFECT_FLAG_ONLY_AGES 2                           // ParticleSystemUpdate leaves the particles alone
#define VEFFECT_FLAG_KEEP_POINTER 4                        // the owner's pointer stays when the system ends
#define VEFFECT_FLAG_UPDATE_MODE1 8                        // VeffectUpdate moves it with mode 1
#define VEFFECT_FLAG_UPDATE_IN_TURN 0x10                   // with mode 2 or 3, in turn
#define VEFFECT_FLAG_NOT_SORTED 0x100                      // not in the world's sorted list
#define VEFFECT_FLAG_PLAIN_OFFSET 0x200                    // the offset isn't turned with the emitter

// status.alive of a bike: CycleKill sets it to 1, and CycleVeffectUpdate to 2 when the bike has exploded
#define CYCLE_ALIVE 0
#define CYCLE_DYING 1
#define CYCLE_DEAD 2

// How the computer moves a bike, from what XAIBikeSplineUpdate and the functions it calls do for each
#define BIKE_FLAG_START_SPLINE 1                           // on the spline of the start
#define BIKE_FLAG_START_MOVED 2                            // and that has begun
#define BIKE_FLAG_SPLINE 8                                 // along its spline, without physics
#define BIKE_FLAG_PHYSICS 0x10                             // by the physics, as a player's
#define BIKE_FLAG_HUMAN 0x20                               // a player steers it
#define BIKE_FLAG_SHORTEN_VIEW 0x40                        // the point it looks at comes nearer, step by step
#define BIKE_FLAG_LENGTHEN_VIEW 0x80                       // or goes away
#define BIKE_FLAG_DEAD 0x100
#define AI_FLAG_SWERVE 1
#define AI_FLAG_SPREAD 2                                   // keeps to a line of its own beside the spline
#define AI_FLAG_OVERTAKE 4
#define AI_STATUS_RACE_READY 1                             // aiGameStatus: XAIRaceInit has run for this race

// The flags of the nodes that join the splines, from what XAI.c does at a node that has one
#define AINODE_START 1
#define AINODE_END 2
#define AINODE_DEATHBOWL_IN 4
#define AINODE_DEATHBOWL_OUT 8
#define AINODE_JUMP_THRUST 0x10                            // a jump that needs full thrust
#define AINODE_SPREAD 0x20
#define AINODE_ALWAYS_TAKE 0x40                            // a branch that must be taken
#define AINODE_PARALLEL 0x80                               // branches that run beside each other
#define AINODE_START_GRID 0x100
#define AINODE_JUMP 0x200
#define AINODE_DEAD_END 0x4000                             // these two are set while the lengths are worked out
#define AINODE_DONE 0x8000

// What a player has to do in a race: bits, from the functions that Criteria_Update calls and the texts of DebugFrontEnd.c
#define CRITERIA_BEST_LAP 1
#define CRITERIA_BEST_RACE 2
#define CRITERIA_JUMP 4                                    // time in the air
#define CRITERIA_KILLS 8
#define CRITERIA_SPEED 0x10
#define CRITERIA_FINISH 0x20
#define CRITERIA_BEAT_TEAM 0x40
#define CRITERIA_BEAT_RIDER 0x80
#define CRITERIA_DESTROY_TEAM 0x100
#define CRITERIA_DESTROY_RIDER 0x200                       // a certain one
#define CRITERIA_DESTROY_RIDERS 0x400                      // a number of them
#define CRITERIA_DESTROY_OBJECTS 0x800
#define CRITERIA_DESTROY_ADVERTS 0x1000
#define CRITERIA_UNUSED 0x2000                             // drawn and tested like the last two, but nothing counts for it
#define CRITERIA_PLACE 0x4000                              // a place in the race

// The time of a frame in microseconds, from GameUpdateSysTime, which counts the frames with it
#define FRAME_TIME_US 16675

// From PhysicsKeepWheelAboveGround, whose local wheelRadius is recorded. A bike's wheels stand this high in its own space
#define BIKE_WHEEL_RADIUS 0.426209f

// Kinds of ground. The triggers are named after what PhysicsSpecialTriggers does for them
#define TRACK_IN_AIR 0
#define TRACK_ROAD 1
#define TRACK_SPEED_STRIP 5
#define TRACK_TRIGGER_BIG_WEAPONS_ON 46
#define TRACK_TRIGGER_BIG_WEAPONS_OFF 47
#define TRACK_TRIGGER_WEATHER_IN 48
#define TRACK_TRIGGER_WEATHER_OUT 49
#define TRACK_TRIGGER_SUNLIGHT_IN 50
#define TRACK_TRIGGER_SUNLIGHT_OUT 51
#define TRACK_TRIGGER_TUNNEL_IN 52
#define TRACK_TRIGGER_TUNNEL_OUT 53
#define TRACK_TRIGGER_DEATH 60

// Particle systems: genericType, from the functions that draw them
#define PARTICLE_GENERIC 0
#define PARTICLE_STRIP 1
#define PARTICLE_SHOCK 2
#define PARTICLE_BANNER 3
#define PARTICLE_POINT 4
#define PARTICLE_LINE 5
#define PARTICLE_ANIMATED 6
#define PARTICLE_XMD 7                                     // each particle is a model
#define PARTICLE_ANIMATED_RANDOM 8                         // starts with any picture
#define PARTICLE_GENERIC_WORLD 9

// moveWithEmitter
#define PARTICLE_MOVE_FREE 0
#define PARTICLE_MOVE_ATTACHED 1
#define PARTICLE_MOVE_EMITTER 2                            // only the place where new ones start
#define PARTICLE_MOVE_FOLLOW 3                             // as far as pFollowEmitterRamp says
#define PARTICLE_MOVE_OWN_EMITTER 4                        // each particle has an emitter

// How far a system is from a camera
#define PARTICLE_CULL_NEAR 0
#define PARTICLE_CULL_THINNED 1
#define PARTICLE_CULL_AWAY 2

// Which ramp ParticleSystemGetRampValue is asked for, from the ramps that are passed with it
#define PARTICLE_RAMP_INITIAL_SPEED 1
#define PARTICLE_RAMP_SIZE 2
#define PARTICLE_RAMP_ROTATION 3
#define PARTICLE_RAMP_ENERGY 4
#define PARTICLE_RAMP_FORCE2 5
#define PARTICLE_RAMP_LOCAL_FORCE 6
#define PARTICLE_RAMP_VELOCITY 7
#define PARTICLE_RAMP_FOLLOW_EMITTER 8

// The bits of sAnim's flags, and one of a camera's in an animated scene
#define ANIM_HIERARCHICAL 4                                // a node's rotation is relative to its parent's, and only the root has positions
#define ANIM_COMPRESSED 8                                  // the rotations are pCompRot's
#define ANIM_FRAMES_SET 0x10                               // whoever draws it has set pCurrFrame, pNextFrame and tween
#define SCENE_CAMERA_COMPRESSED 8                          // the rotations are pFrameCompQtn's

// dirtyRenderStates: which registers of the GS XRenderStateData has to write, named after them
#define XDIRTY_CLAMP 1
#define XDIRTY_TEST 2
#define XDIRTY_SCISSOR 4
#define XDIRTY_FILTER 8                                    // XTexFilter sets it, but no register belongs to it
#define XDIRTY_ZBUF 0x10
#define XDIRTY_TEX0 0x20
#define XDIRTY_ALPHA 0x40
#define XDIRTY_TEXA 0x80
#define XDIRTY_DITHER 0x100
#define XDIRTY_FOGCOL 0x200
#define XDIRTY_COLCLAMP 0x400
#define XDIRTY_FRAME 0x800
#define XDIRTY_ALL 0xFFFFFFFF

// The steps of saving to a memory card and of deleting a save, and those of one file in them (memcard_ps2.c)
#define MEMCARD_STEP_CHECK_DIR 0
#define MEMCARD_STEP_MAKE_DIR 1
#define MEMCARD_STEP_ENTER_DIR 2
#define MEMCARD_STEP_MAKE_HEADER 3
#define MEMCARD_STEP_WRITE_HEADER 4
#define MEMCARD_STEP_WRITE_ICON1 5
#define MEMCARD_STEP_WRITE_ICON2 6
#define MEMCARD_STEP_WRITE_ICON3 7
#define MEMCARD_STEP_ADD_CHECKSUM 8
#define MEMCARD_STEP_WRITE_DATA 9
#define MEMCARD_STEP_FIND_HEADER 10
#define MEMCARD_STEP_ERASE_HEADER 11
#define MEMCARD_STEP_FIND_ICON1 12
#define MEMCARD_STEP_ERASE_ICON1 13
#define MEMCARD_STEP_FIND_ICON2 14
#define MEMCARD_STEP_ERASE_ICON2 15
#define MEMCARD_STEP_FIND_ICON3 16
#define MEMCARD_STEP_ERASE_ICON3 17
#define MEMCARD_STEP_FIND_DATA 18
#define MEMCARD_STEP_ERASE_DATA 19
#define MEMCARD_STEP_FIND_DIR 20
#define MEMCARD_STEP_ERASE_DIR 21
#define MEMCARD_FILE_IDLE 0
#define MEMCARD_FILE_OPEN 1
#define MEMCARD_FILE_WAIT_OPEN 2
#define MEMCARD_FILE_WRITE 3
#define MEMCARD_FILE_WAIT_WRITE 4
#define MEMCARD_FILE_CLOSE 5
#define MEMCARD_FILE_WAIT_CLOSE 6
#define MEMCARD_FILE_LOOK 7
#define MEMCARD_FILE_WAIT_LOOK 8
#define MEMCARD_FILE_ERASE 9
#define MEMCARD_FILE_WAIT_ERASE 10

// The menus (FeckLib): an option's optionFlags, from the arguments of ScriptFnFeckSetOptionGrey, and an object's objectFlags, from the functions that
// draw it
#define FECK_OPTION_GREY 1
#define FECK_OPTION_REMOVED 2
#define FECK_OPTION_DISABLED 4
#define FECK_OBJ_FULL_SCREEN 1                             // a layer that fills the screen
#define FECK_OBJ_COLOURS_CHILDREN 4                        // a layer gives its colour to its objects
#define FECK_OBJ_TILED 8                                   // the texture is repeated
#define FECK_OBJ_TEXTURED 0x10
#define FECK_OBJ_DEFAULT_LAYER 0x20                        // the layer that a menu begins with
#define FECK_OBJ_DEFAULT_OPTION 0x40                       // a layer that begins with its default option each time, not with the last one
#define FECK_OBJ_HIDDEN 0x400
#define FECK_OBJ_GREYED 0x800
#define FECK_OBJ_OWN_STATE 0x1000                          // doesn't change its state with its layer

// The states of the decoders of films (MpegStr, FMV)
#define VIDEODEC_RUNS 0
#define VIDEODEC_ABORTED 1
#define VIDEODEC_FLUSHED 2                                 // all of the film has been read
#define VIDEODEC_ENDED 3
#define AUDIODEC_INIT 0                                    // waits for the header
#define AUDIODEC_PRESET 1                                  // fills the I/O processor's buffer
#define AUDIODEC_PLAY 2
#define AUDIODEC_PAUSE 3

// Sound: the calls to the driver on the I/O processor, and the commands that SND_RPC_COMMANDS brings it, named after the function that sends them
#define SND_RPC_INIT 0x100
#define SND_RPC_COMMANDS 0x800
#define SND_RPC_TERM 0x900
#define SND_RPC_RESET_VOLS 0x1700
#define SND_CMD_CREATE_SOURCE 0x200
#define SND_CMD_DESTROY_SOURCE 0x300
#define SND_CMD_LOAD_BANK 0x400
#define SND_CMD_SET_GROUP_VOL 0x500
#define SND_CMD_UNLOAD_BANK 0xA00
#define SND_CMD_SET_LISTENER_POS 0xB00
#define SND_CMD_SET_LISTENER_VEL 0xC00
#define SND_CMD_SET_LISTENER_MAT 0xD00
#define SND_CMD_SET_NUM_LISTENERS 0xE00
#define SND_CMD_PAUSE_ALL 0xF00
#define SND_CMD_UNPAUSE_ALL 0x1000
#define SND_CMD_SET_LISTENER_REVERB_LEVEL 0x1100
#define SND_CMD_FLAG_BANK_FOR_UNLOAD 0x1200
#define SND_CMD_UNLOAD_FLAGGED_BANKS 0x1300
#define SND_CMD_SET_MODE 0x1400
#define SND_CMD_STOP_ALL 0x1500
#define SND_CMD_SET_GROUP_PITCH 0x1600
#define SND_CMD_SET_ROOT 0x1A00
#define SND_CMD_SET_BANK_NAME_PREFIX 0x1B00
#define SND_CMD_SET_BASE_STREAM_NUM 0x1C00
#define SND_CMD_CREATE_MASTER_SOURCE 0x1D00
#define SND_CMD_RELEASE_MASTER_SOURCE 0x1E00
#define SND_CMD_PLAY 0x10100
#define SND_CMD_STOP 0x10200
#define SND_CMD_OVERRIDE_VOL 0x10300
#define SND_CMD_OVERRIDE_PAN 0x10400
#define SND_CMD_OVERRIDE_FREQ 0x10500
#define SND_CMD_SET_PUTT_RATE 0x10600
#define SND_CMD_PAUSE_SOURCE 0x10A00
#define SND_CMD_UNPAUSE_SOURCE 0x10B00
#define SND_CMD_SET_3D_PROPS 0x10C00
#define SND_CMD_SET_SOURCE_REVERB_LEVEL 0x10D00
#define SND_CMD_QUEUE_NEXT_SOURCE 0x10E00
#define SND_CMD_SET_PITCH 0x10F00
#define SND_CMD_SET_SOURCE_MASTER 0x11000
#define SND_CMD_SET_MASTER_PROPS 0x11100
#define SND_CMD_OVERRIDE_3D_DISTANCE_SETTINGS 0x11200
#define SND_MAX_COMMANDS 512                               // the size of gCmndBuffer
#define SND_ARG_BUFFER_LIMIT 16320                         // no command begins behind it; gRPCArgBuffer has 64 bytes more
#define SND_MAX_SOURCES 255
#define SND_MAX_MASTERS 64

// gSndSourceAllocated: the address of the owner's variable, and flags
#define SND_SOURCE_HOLDER 0x0FFFFFFF                       // the bits of the address
#define SND_SOURCE_TAKEN 0x10000000
#define SND_SOURCE_FREE_WHEN_SENT 0x40000000
#define SND_SOURCE_FREE_WHEN_REPORTED 0x80000000

// The second argument of SndDestroySource
#define SND_DESTROY_NOW 1
#define SND_DESTROY_AT_END 2                               // when the sound has come to its end

// The calls to the driver that reads streams, named after the function that sends them
#define STREAM_RPC_INIT 0
#define STREAM_RPC_CREATE 1
#define STREAM_RPC_DESTROY 2
#define STREAM_RPC_GET_STATE 5
#define STREAM_RPC_OPEN_SOURCE 10
#define STREAM_RPC_CLOSE_SOURCE 11
#define STREAM_RPC_READ_SOURCE 12
#define STREAM_RPC_GET_SIZE 13
#define STREAM_RPC_GET_TOC 14
#define STREAM_RPC_OPEN_FILE 15
#define STREAM_RPC_CLOSE_FILE 16
#define STREAM_RPC_READ_FILE 17
#define STREAM_RPC_GET_FILE_SIZE 18
#define STREAM_RPC_CONTINUE 19
#define STREAM_RPC_OPEN_FROM_BANK 22
#define STREAM_RPC_PLAY 28
#define STREAM_RPC_STOP 29
#define STREAM_RPC_RESET 30
#define STREAM_RPC_READ_ENTRY 52
#define STREAM_RPC_GET_ENTRY_SIZE 53
#define STREAM_RPC_PULL_AUDIO 100

#endif
