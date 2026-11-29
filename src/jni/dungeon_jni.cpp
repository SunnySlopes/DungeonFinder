#include <minecraft_finders/dungeon.hpp>
#include <jni.h>

#include <string>

namespace {

std::string jstring_to_utf8(JNIEnv *env, jstring s) {
    if (!s)
        return {};
    const char *chars = env->GetStringUTFChars(s, nullptr);
    std::string out = chars ? chars : "";
    if (chars)
        env->ReleaseStringUTFChars(s, chars);
    return out;
}

jobject make_dungeon(JNIEnv *env, jclass dungeonCls, jmethodID dungeonCtor, const dungeon::Hit &h) {
    jstring jmob = env->NewStringUTF(dungeon::mob_name(h.mob));
    jstring jlayer = env->NewStringUTF(dungeon::layer_name(h.layer));
    jstring jsource = env->NewStringUTF(dungeon::source_name(h.source));
    jobject obj = env->NewObject(dungeonCls, dungeonCtor, jint(h.x), jint(h.y), jint(h.z), jmob, jlayer,
                                 jsource, jint(h.xr), jint(h.zr));
    env->DeleteLocalRef(jmob);
    env->DeleteLocalRef(jlayer);
    env->DeleteLocalRef(jsource);
    return obj;
}

}  // namespace

extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_sunnyslopes_dungeonfinder_DungeonBridge_nativeSearch(
    JNIEnv *env, jclass, jstring jseed, jstring jversion, jint minX, jint maxX, jint minZ,
    jint maxZ, jint threads, jstring jmobFilter, jstring jlayerFilter, jstring jsourceFilter,
    jint tileBlocks) {
    try {
        dungeon::Options opt;
        opt.seed_text = jstring_to_utf8(env, jseed);
        opt.version = jstring_to_utf8(env, jversion);
        opt.min_x = minX;
        opt.max_x = maxX;
        opt.min_z = minZ;
        opt.max_z = maxZ;
        opt.threads = threads;
        opt.tile_blocks = tileBlocks;
        if (!dungeon::parse_mob_filter(jstring_to_utf8(env, jmobFilter), opt)) {
            env->ThrowNew(env->FindClass("java/lang/IllegalArgumentException"), "invalid mob filter");
            return nullptr;
        }
        if (!dungeon::parse_layer_filter(jstring_to_utf8(env, jlayerFilter), opt)) {
            env->ThrowNew(env->FindClass("java/lang/IllegalArgumentException"), "invalid layer filter");
            return nullptr;
        }
        if (!dungeon::parse_source_filter(jstring_to_utf8(env, jsourceFilter), opt)) {
            env->ThrowNew(env->FindClass("java/lang/IllegalArgumentException"), "invalid source filter");
            return nullptr;
        }

        auto hits = dungeon::search(opt);
        jclass cls = env->FindClass("com/sunnyslopes/dungeonfinder/Dungeon");
        if (!cls)
            return nullptr;
        jmethodID ctor = env->GetMethodID(
            cls, "<init>", "(IIILjava/lang/String;Ljava/lang/String;Ljava/lang/String;II)V");
        if (!ctor)
            return nullptr;
        jobjectArray arr = env->NewObjectArray(jsize(hits.size()), cls, nullptr);
        for (size_t i = 0; i < hits.size(); ++i) {
            jobject obj = make_dungeon(env, cls, ctor, hits[i]);
            env->SetObjectArrayElement(arr, jsize(i), obj);
            env->DeleteLocalRef(obj);
        }
        return arr;
    } catch (const std::exception &ex) {
        env->ThrowNew(env->FindClass("java/lang/RuntimeException"), ex.what());
        return nullptr;
    }
}

extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_sunnyslopes_dungeonfinder_DungeonBridge_nativeSearchMulti(
    JNIEnv *env, jclass, jstring jseed, jstring jversion, jint minX, jint maxX, jint minZ,
    jint maxZ, jint threads, jstring jmobFilter, jstring jsourceFilter, jint minLinks,
    jint tileBlocks) {
    try {
        dungeon::Options opt;
        opt.seed_text = jstring_to_utf8(env, jseed);
        opt.version = jstring_to_utf8(env, jversion);
        opt.min_x = minX;
        opt.max_x = maxX;
        opt.min_z = minZ;
        opt.max_z = maxZ;
        opt.threads = threads;
        opt.tile_blocks = tileBlocks;
        if (!dungeon::parse_mob_filter(jstring_to_utf8(env, jmobFilter), opt)) {
            env->ThrowNew(env->FindClass("java/lang/IllegalArgumentException"), "invalid mob filter");
            return nullptr;
        }
        if (!dungeon::parse_source_filter(jstring_to_utf8(env, jsourceFilter), opt)) {
            env->ThrowNew(env->FindClass("java/lang/IllegalArgumentException"), "invalid source filter");
            return nullptr;
        }

        auto clusters = dungeon::search_multi(opt, int(minLinks));
        jclass dungeonCls = env->FindClass("com/sunnyslopes/dungeonfinder/Dungeon");
        jclass clusterCls = env->FindClass("com/sunnyslopes/dungeonfinder/Cluster");
        if (!dungeonCls || !clusterCls)
            return nullptr;
        jmethodID dungeonCtor = env->GetMethodID(
            dungeonCls, "<init>", "(IIILjava/lang/String;Ljava/lang/String;Ljava/lang/String;II)V");
        jmethodID clusterCtor = env->GetMethodID(
            clusterCls, "<init>", "(IIIID[Lcom/sunnyslopes/dungeonfinder/Dungeon;)V");
        if (!dungeonCtor || !clusterCtor)
            return nullptr;

        jobjectArray arr = env->NewObjectArray(jsize(clusters.size()), clusterCls, nullptr);
        for (size_t i = 0; i < clusters.size(); ++i) {
            const auto &c = clusters[i];
            jobjectArray spawners = env->NewObjectArray(jsize(c.spawners.size()), dungeonCls, nullptr);
            for (size_t j = 0; j < c.spawners.size(); ++j) {
                jobject d = make_dungeon(env, dungeonCls, dungeonCtor, c.spawners[j]);
                env->SetObjectArrayElement(spawners, jsize(j), d);
                env->DeleteLocalRef(d);
            }
            jobject obj = env->NewObject(clusterCls, clusterCtor, jint(c.x), jint(c.y), jint(c.z),
                                         jint(c.links), jdouble(c.origin_distance), spawners);
            env->SetObjectArrayElement(arr, jsize(i), obj);
            env->DeleteLocalRef(obj);
            env->DeleteLocalRef(spawners);
        }
        return arr;
    } catch (const std::exception &ex) {
        env->ThrowNew(env->FindClass("java/lang/RuntimeException"), ex.what());
        return nullptr;
    }
}
