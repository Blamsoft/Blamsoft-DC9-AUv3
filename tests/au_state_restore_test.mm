// Host-side checks for AUv3DC9 state save and restore.
//
// A fresh audio unit still has factory kernel defaults. Restore must apply the
// saved document to both the parameter tree and the kernel, including documents
// written by 1.2.0 that have no dc9.parameters snapshot.

#import <AudioToolbox/AudioToolbox.h>
#import <Foundation/Foundation.h>
#import <DC9Framework/DC9AU.h>

#include <cmath>
#include <cstdio>

static int g_fails = 0;

static void expect(bool ok, const char* msg) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        g_fails++;
    }
}

static AudioComponentDescription dc9Description() {
    AudioComponentDescription desc = {0};
    desc.componentType = kAudioUnitType_Effect;
    desc.componentSubType = 'fltr';
    desc.componentManufacturer = 'Blam';
    return desc;
}

static AUv3DC9* makeUnit() {
    NSError* error = nil;
    AUv3DC9* unit = [[AUv3DC9 alloc] initWithComponentDescription:dc9Description()
                                                         options:0
                                                           error:&error];
    if (unit == nil) {
        std::fprintf(stderr, "FAIL: could not create AUv3DC9 (%s)\n",
                     error.localizedDescription.UTF8String);
        g_fails++;
    }
    return unit;
}

static AUParameter* parameterNamed(AUv3DC9* unit, NSString* identifier) {
    for (AUParameter* param in unit.parameterTree.allParameters) {
        if ([param.identifier isEqualToString:identifier]) {
            return param;
        }
    }
    return nil;
}

static void setParam(AUv3DC9* unit, NSString* identifier, float value) {
    AUParameter* param = parameterNamed(unit, identifier);
    expect(param != nil, "parameter exists");
    [param setValue:value];
}

static float treeValue(AUv3DC9* unit, NSString* identifier) {
    AUParameter* param = parameterNamed(unit, identifier);
    expect(param != nil, "parameter exists");
    AUImplementorValueProvider provider = unit.parameterTree.implementorValueProvider;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wnonnull"
    unit.parameterTree.implementorValueProvider = nil;
#pragma clang diagnostic pop
    float value = param.value;
    unit.parameterTree.implementorValueProvider = provider;
    return value;
}

static float kernelValue(AUv3DC9* unit, NSString* identifier) {
    AUParameter* param = parameterNamed(unit, identifier);
    expect(param != nil, "parameter exists");
    // implementorValueProvider reads the kernel goal.
    return param.value;
}

static void expectNear(float actual, float expected, const char* msg) {
    expect(std::fabs(actual - expected) < 0.001f, msg);
    if (std::fabs(actual - expected) >= 0.001f) {
        std::fprintf(stderr, "  got %.4f expected %.4f\n", actual, expected);
    }
}

static void applySavedSettings(AUv3DC9* unit) {
    setParam(unit, @"tone", 2.0f);
    setParam(unit, @"drive", 8.0f);
    setParam(unit, @"level", 3.0f);
    setParam(unit, @"mix", 40.0f);
}

static void expectSavedSettings(AUv3DC9* unit, const char* prefix) {
    char msg[160];
    std::snprintf(msg, sizeof(msg), "%s tree tone", prefix);
    expectNear(treeValue(unit, @"tone"), 2.0f, msg);
    std::snprintf(msg, sizeof(msg), "%s kernel tone", prefix);
    expectNear(kernelValue(unit, @"tone"), 2.0f, msg);
    std::snprintf(msg, sizeof(msg), "%s tree drive", prefix);
    expectNear(treeValue(unit, @"drive"), 8.0f, msg);
    std::snprintf(msg, sizeof(msg), "%s kernel drive", prefix);
    expectNear(kernelValue(unit, @"drive"), 8.0f, msg);
    std::snprintf(msg, sizeof(msg), "%s tree level", prefix);
    expectNear(treeValue(unit, @"level"), 3.0f, msg);
    std::snprintf(msg, sizeof(msg), "%s kernel level", prefix);
    expectNear(kernelValue(unit, @"level"), 3.0f, msg);
    std::snprintf(msg, sizeof(msg), "%s tree mix", prefix);
    expectNear(treeValue(unit, @"mix"), 40.0f, msg);
    std::snprintf(msg, sizeof(msg), "%s kernel mix", prefix);
    expectNear(kernelValue(unit, @"mix"), 40.0f, msg);
}

static void testSnapshotRoundTrip() {
    AUv3DC9* source = makeUnit();
    applySavedSettings(source);
    NSDictionary* state = source.fullState;
    expect([state[@"dc9.parameters"] isKindOfClass:[NSDictionary class]],
           "fullState stores a parameter snapshot");

    AUv3DC9* restored = makeUnit();
    expectNear(kernelValue(restored, @"mix"), 100.0f, "fresh unit starts at the factory mix");
    restored.fullState = state;
    expectSavedSettings(restored, "snapshot restore");
}

static void testDocumentRoundTrip() {
    AUv3DC9* source = makeUnit();
    applySavedSettings(source);
    NSDictionary* state = source.fullStateForDocument;
    expect([state[@"dc9.parameters"] isKindOfClass:[NSDictionary class]],
           "fullStateForDocument stores a parameter snapshot");

    AUv3DC9* restored = makeUnit();
    restored.fullStateForDocument = state;
    expectSavedSettings(restored, "document restore");
}

static void testLegacyStateWithoutSnapshot() {
    AUv3DC9* source = makeUnit();
    applySavedSettings(source);
    NSMutableDictionary* legacy = [source.fullState mutableCopy];
    [legacy removeObjectForKey:@"dc9.parameters"];
    expect(legacy[@"dc9.parameters"] == nil, "legacy document has no snapshot");

    AUv3DC9* restored = makeUnit();
    restored.fullState = legacy;
    expectSavedSettings(restored, "legacy restore");
}

int main() {
    @autoreleasepool {
        testSnapshotRoundTrip();
        testDocumentRoundTrip();
        testLegacyStateWithoutSnapshot();
        if (g_fails) {
            std::fprintf(stderr, "%d state restore checks failed\n", g_fails);
            return 1;
        }
        std::printf("all state restore checks passed\n");
        return 0;
    }
}
