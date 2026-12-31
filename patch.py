"""Aplica o Turnip (driver importável), o modloader, o modo gráfico mobile e usa -mcpu=generic (sem LSE). Rodar na raiz do repositório: python patch.py"""
import argparse
import pathlib
import re
import subprocess
import sys

MANIFEST = pathlib.Path('android-port/app/AndroidManifest.xml')
# The package of the built app. Change it here, or with: python patch.py --package nl.sasrt.app
PACKAGE = 'nl.sasrt.vkt'

PATCH = r'''diff --git a/Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlFile/Common/SlFileSystemPackFile.cpp b/Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlFile/Common/SlFileSystemPackFile.cpp
index 867fe73..190901f 100644
--- a/Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlFile/Common/SlFileSystemPackFile.cpp
+++ b/Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlFile/Common/SlFileSystemPackFile.cpp
@@ -342,9 +342,109 @@ const SlPackFileTOCEntry* SlFileSystemPackFile::FindTOCEntryByName(const SlStrin
 	return 0;
 }
 
+#ifdef __ANDROID__
+// Mods (Android port): a file under mods_files/<the game's path, in lower case> is read in place of the one in the
+// pack. The table of contents and the packs stay as they are.
+namespace
+{
+	bool ModPath(const char* name, char* path, unsigned int size)
+	{
+		unsigned int at = sprintf_s(path, size, "mods_files/");
+		const unsigned int start = at;
+		for (; *name != '\0'; ++name)
+		{
+			const char c = SlPackFile_NormalisePathChar(*name);
+			if (c == '/' && (at == start || path[at - 1] == '/'))
+			{
+				continue;
+			}
+			if (at + 1 >= size)
+			{
+				return false;
+			}
+			path[at++] = c;
+		}
+		path[at] = '\0';
+		return at > start;
+	}
+
+	FILE* OpenMod(const char* name, unsigned int& size)
+	{
+		char path[512];
+		if (!ModPath(name, path, sizeof(path)))
+		{
+			return 0;
+		}
+		FILE* const file = fopen(path, "rb");
+		if (file == 0)
+		{
+			return 0;
+		}
+		// (a folder opens too, and then has no size to give)
+		long length = -1;
+		if (fseek(file, 0, SEEK_END) == 0)
+		{
+			length = ftell(file);
+		}
+		if (length < 0 || length >= 0x7FFFFFFF)
+		{
+			fclose(file);
+			return 0;
+		}
+		size = static_cast<unsigned int>(length);
+		return file;
+	}
+
+	class SlFileHandleMod : public SlFileHandle
+	{
+	public:
+		SlFileHandleMod(FILE* file, unsigned int size, const SlStringT<char>& path) : m_file(file), m_size(size), m_path(path) {}
+		virtual ~SlFileHandleMod() { fclose(m_file); }
+		virtual unsigned int GetSize() const override { return m_size; }
+		virtual SlFileDevice GetDevice() const override { return SlFileDevice_Default; }
+		virtual const SlStringT<char>& GetPathAndFilename() const override { return m_path; }
+		virtual bool FileThread_IsFileOpen() override { return true; }
+		virtual unsigned int FileThread_Open() override { return (m_flags & 0xFF) >> 3 & 1; }
+		virtual unsigned int FileThread_Write(const void*, unsigned int) override { return kResult_Failed; }
+		virtual unsigned int FileThread_Close() override { return kResult_Ok; }
+		virtual unsigned int FileThread_Seek(unsigned int position) override
+		{
+			if (position >= m_size)
+			{
+				return kResult_Failed;
+			}
+			SetPositionInFile(position);
+			return kResult_Ok;
+		}
+		virtual unsigned int FileThread_Read(void* buffer, unsigned int size) override
+		{
+			if (fseek(m_file, GetPositionInFile(), SEEK_SET) != 0)
+			{
+				return kResult_Failed;
+			}
+			const unsigned int read = static_cast<unsigned int>(fread(buffer, 1, size, m_file));
+			memset(static_cast<char*>(buffer) + read, 0, size - read);
+			return kResult_Ok;
+		}
+
+	private:
+		FILE* m_file;
+		unsigned int m_size;
+		SlStringT<char> m_path;
+	};
+}
+#endif
+
 // a handle of a file in one of the packs
 SlFileHandle* SlFileSystemPackFile::CreateFileHandle(const SlStringT<char>& name, unsigned int)
 {
+#ifdef __ANDROID__
+	unsigned int modSize = 0;
+	if (FILE* const mod = OpenMod(name.AsChar(), modSize))
+	{
+		return new SlFileHandleMod(mod, modSize, name);
+	}
+#endif
 	const SlPackFileTOCEntry* const entry = FindTOCEntryByName(name, false, 0);
 	if (entry != 0 && (entry->m_flags & 1) == 0)
 	{
@@ -355,6 +455,13 @@ SlFileHandle* SlFileSystemPackFile::CreateFileHandle(const SlStringT<char>& name
 
 bool SlFileSystemPackFile::GetFileSize(unsigned int& size, const SlStringT<char>& name) const
 {
+#ifdef __ANDROID__
+	if (FILE* const mod = OpenMod(name.AsChar(), size))
+	{
+		fclose(mod);
+		return true;
+	}
+#endif
 	const SlPackFileTOCEntry* const entry = FindTOCEntryByName(name, false, 0);
 	if (entry != 0)
 	{
@@ -426,6 +533,14 @@ bool SlFileSystemPackFile::DoesDirectoryExist(const SlStringT<char>& path) const
 
 bool SlFileSystemPackFile::DoesFileExist(const SlStringT<char>& name) const
 {
+#ifdef __ANDROID__
+	unsigned int modSize = 0;
+	if (FILE* const mod = OpenMod(name.AsChar(), modSize))
+	{
+		fclose(mod);
+		return true;
+	}
+#endif
 	const SlPackFileTOCEntry* const entry = FindTOCEntryByName(name, false, 0);
 	if (entry == 0)
 	{
diff --git a/Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlRender/PcDx9/SlMaterialRegistration_Platform.cpp b/Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlRender/PcDx9/SlMaterialRegistration_Platform.cpp
index 0ca5a95..b763c43 100644
--- a/Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlRender/PcDx9/SlMaterialRegistration_Platform.cpp
+++ b/Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlRender/PcDx9/SlMaterialRegistration_Platform.cpp
@@ -16,6 +16,9 @@
 #include "SlSceneManager/Common/SlUpscaling.h"
 #include "SlCore/Common/SlDebug.h"
 #include <d3d9.h>
+#include <stdlib.h>
+#include <string.h>
+#include <vector>
 
 namespace
 {
@@ -109,6 +112,10 @@ void __stdcall SlMaterialBinding_PlatformRegister(SlMaterialBinding* binding, Sl
 	}
 }
 
+#ifdef __ANDROID__
+#include "SlMobileShader.h"
+#endif
+
 void SlShader_PlatformRegister(SlRenderContext* context, SlShader* shader)
 {
 	for (unsigned int i = 0; i < shader->m_vertexProgramCount; ++i)
@@ -132,6 +139,20 @@ void SlShader_PlatformRegister(SlRenderContext* context, SlShader* shader)
 		}
 		else
 		{
+#ifdef __ANDROID__
+			// the mobile look (SART_MOBILE, the mods' graphics.txt): flat normal maps and no specular maps
+			const char* const mobile = getenv("SART_MOBILE");
+			if (mobile != 0 && mobile[0] == '1')
+			{
+				std::vector<unsigned int> simple;
+				if (SlMobileShader_Simplify(reinterpret_cast<const unsigned int*>(program->m_pProgram->m_pCode),
+						0x10000, simple) && // (it stops at the program's end token)
+					context->m_pDevice->CreatePixelShader(reinterpret_cast<const DWORD*>(&simple[0]), &program->m_pPixelShader) == D3D_OK)
+				{
+					continue;
+				}
+			}
+#endif
 			context->m_pDevice->CreatePixelShader(program->m_pProgram->m_pCode, &program->m_pPixelShader);
 		}
 	}
diff --git a/Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlRender/PcDx9/SlMobileShader.h b/Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlRender/PcDx9/SlMobileShader.h
new file mode 100644
index 0000000..2b8e5e6
--- /dev/null
+++ b/Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlRender/PcDx9/SlMobileShader.h
@@ -0,0 +1,154 @@
+#pragma once
+// Mods (Android port): a pixel shader (Direct3D 9, ps_3_0) as the mobile version would draw it. Every read of a normal
+// map gives a flat normal and every read of a specular map gives nothing; the rest of the program stays. The samplers
+// are told apart by their names in the program's constant table. A read is as long as or longer than the move that
+// takes its place, so no jump in the program moves.
+#include <string.h>
+#include <vector>
+
+// false (and 'out' unused): nothing to change in this program, or it isn't one this can read
+inline bool SlMobileShader_Simplify(const unsigned int* code, unsigned int words, std::vector<unsigned int>& out)
+{
+	if (words < 2 || code[0] != 0xFFFF0300u)
+	{
+		return false;
+	}
+	int value[16];           // of each sampler: -1 as it is, 0 a flat normal, 1 nothing
+	bool used[224] = {};     // the float constants that are taken
+	for (int i = 0; i < 16; ++i)
+	{
+		value[i] = -1;
+	}
+	bool wanted = false;
+	bool ended = false;
+	unsigned int at = 1;
+	while (at < words && !ended)
+	{
+		const unsigned int token = code[at];
+		const unsigned int op = token & 0xFFFF;
+		if (op == 0xFFFF)
+		{
+			ended = true;
+			break;
+		}
+		const unsigned int length = op == 0xFFFE ? token >> 16 & 0x7FFF : token >> 24 & 0xF;
+		if (length >= words - at)
+		{
+			return false;
+		}
+		if (op == 0xFFFE && length >= 8 && code[at + 1] == 0x42415443u) // the constant table, "CTAB"
+		{
+			const char* const table = reinterpret_cast<const char*>(code + at + 2);
+			const unsigned int size = (length - 1) * 4;
+			unsigned int count, first;
+			memcpy(&count, table + 12, 4);
+			memcpy(&first, table + 16, 4);
+			if (first > size || count > (size - first) / 20)
+			{
+				return false;
+			}
+			for (unsigned int i = 0; i < count; ++i)
+			{
+				unsigned int nameAt;
+				unsigned short set, index, registers;
+				memcpy(&nameAt, table + first + i * 20, 4);
+				memcpy(&set, table + first + i * 20 + 4, 2);
+				memcpy(&index, table + first + i * 20 + 6, 2);
+				memcpy(&registers, table + first + i * 20 + 8, 2);
+				// (not memchr: the Android host does not give the game that function)
+				unsigned int end = nameAt;
+				while (end < size && table[end] != 0)
+				{
+					++end;
+				}
+				if (end >= size)
+				{
+					return false;
+				}
+				const char* const name = table + nameAt;
+				if (set == 2) // float constants
+				{
+					for (unsigned int r = index; r < static_cast<unsigned int>(index) + registers && r < 224; ++r)
+					{
+						used[r] = true;
+					}
+				}
+				else if (set == 3 && index < 16) // a sampler
+				{
+					if (strcmp(name, "gNormalTexture") == 0 || strcmp(name, "gDetailNormalTexture") == 0)
+					{
+						value[index] = 0;
+						wanted = true;
+					}
+					else if (strcmp(name, "gSpecularTexture") == 0)
+					{
+						value[index] = 1;
+						wanted = true;
+					}
+				}
+			}
+		}
+		else if (op == 81 && length == 5 && (code[at + 1] & 0x7FF) < 224) // def c#
+		{
+			used[code[at + 1] & 0x7FF] = true;
+		}
+		at += 1 + length;
+	}
+	if (!wanted || !ended)
+	{
+		return false;
+	}
+	int constant[2] = { -1, -1 };
+	for (int r = 223, found = 0; r >= 0 && found < 2; --r)
+	{
+		if (!used[r])
+		{
+			constant[found++] = r;
+		}
+	}
+	if (constant[1] < 0)
+	{
+		return false;
+	}
+	// (0.5, 0.5, 1, 0.5) is a flat normal both for maps kept in rgb and for those kept in alpha and green
+	static const float kValues[2][4] = { { 0.5f, 0.5f, 1.0f, 0.5f }, { 0.0f, 0.0f, 0.0f, 0.0f } };
+	out.clear();
+	out.push_back(code[0]);
+	for (int i = 0; i < 2; ++i)
+	{
+		out.push_back(0x05000051u);
+		out.push_back(0xA00F0000u | constant[i]);
+		unsigned int bits[4];
+		memcpy(bits, kValues[i], sizeof(bits));
+		out.insert(out.end(), bits, bits + 4);
+	}
+	bool changed = false;
+	at = 1;
+	while (code[at] != 0x0000FFFFu)
+	{
+		const unsigned int token = code[at];
+		const unsigned int op = token & 0xFFFF;
+		const unsigned int length = op == 0xFFFE ? token >> 16 & 0x7FFF : token >> 24 & 0xF;
+		// texld, texldd, texldl, without a predicate
+		if ((op == 66 || op == 93 || op == 95) && length >= 3 && (token & 0x10000000u) == 0)
+		{
+			const unsigned int sampler = code[at + 3];
+			const unsigned int type = (sampler >> 28 & 7) | (sampler >> 8 & 0x18);
+			const unsigned int number = sampler & 0x7FF;
+			if (type == 10 && number < 16 && value[number] >= 0)
+			{
+				out.push_back(0x02000001u); // mov
+				out.push_back(code[at + 1]);
+				out.push_back(0xA0000000u | (sampler & 0x00FF0000u) | constant[value[number]]);
+				out.insert(out.end(), length - 2, 0u); // nop
+				at += 1 + length;
+				changed = true;
+				continue;
+			}
+		}
+		out.insert(out.end(), code + at, code + at + 1 + length);
+		at += 1 + length;
+	}
+	out.push_back(0x0000FFFFu);
+	return changed;
+}
diff --git a/Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlSceneManager/Common/SlSceneTonalBloomColourGradingTask.cpp b/Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlSceneManager/Common/SlSceneTonalBloomColourGradingTask.cpp
index ae755e6..616a3df 100644
--- a/Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlSceneManager/Common/SlSceneTonalBloomColourGradingTask.cpp
+++ b/Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlSceneManager/Common/SlSceneTonalBloomColourGradingTask.cpp
@@ -8,6 +8,7 @@
 #include "SlResPtr.h"
 #include "SlRender/PcDx9/SlRenderContext.h"
 #include "SlSceneTonalBloomColourGradingTask.h"
+#include <stdlib.h>
 #include "SlAntiAliasing.h"
 #include "SlMotionVectors.h"
 #include "SlUpscaling.h"
@@ -484,6 +485,14 @@ namespace
 	IDirect3DPixelShader9* g_SlComposite_programs[2] = { 0, 0 };
 	int g_SlComposite_broken = 0;
 
+	// a colour setting of the graphics mod, in percent (100 when not set)
+	int SlComposite_Percent(const char* name)
+	{
+		const char* const value = getenv(name);
+		const int percent = value != 0 ? atoi(value) : 100;
+		return percent < 0 ? 0 : percent > 300 ? 300 : percent;
+	}
+
 	// the program of pass 6 (0) or 7 (1), or 0 when it can't be made (the material's own is left)
 	IDirect3DPixelShader9* SlComposite_Get(IDirect3DDevice9* device, unsigned int motionBlur)
 	{
@@ -496,6 +505,8 @@ namespace
 			"float4 control : register(c45);\n"
 			"float4 exposure : register(c48);\n"
 			"float4 blur : register(c49);\n"
+			"float4 lookScale : register(c220);\n"
+			"float4 look : register(c221);\n"  // x: contrast, y: saturation
 			"sampler2D scene : register(s0);\n"
 			"sampler2D bloom : register(s1);\n"
 			"sampler3D grading : register(s3);\n"
@@ -511,6 +522,10 @@ namespace
 			"	c += bloomScale.rgb * b.rgb;\n"
 			"	c = exp2(log2(abs(c)) / control.w);\n"
 			"	c = lerp(c, tex3D(grading, c).rgb, gradingMul.w);\n"
+			// the graphics mod's colours: tint and brightness, contrast, saturation (all 1: unchanged)
+			"	c = (saturate(c) * lookScale.rgb - 0.5) * look.x + 0.5;\n"
+			"	c = lerp(dot(c, float3(0.299, 0.587, 0.114)).xxx, c, look.y);\n"
+			"	c = saturate(c);\n"
 			"	return saturate(float4(c, sqrt(dot(c, float3(0.299, 0.587, 0.114)))));\n"
 			"}\n"
 			"float4 Dither(float4 c, float2 pixel)\n"
@@ -1134,7 +1149,14 @@ void SlSceneTonalBloomColourGradingTask::FinalComposite(SlRenderContext& context
 	grade.SetAddressW(SlTextureAddress_Clamp);
 	m_post->SetTexture(context, 0, &scene);
 	m_post->SetSamplerState(context, 0, point);
+#ifdef __ANDROID__
+	// not in the original: the mobile look has no bloom (SART_MOBILE); without a texture the sampler reads black
+	const char* const mobile = getenv("SART_MOBILE");
+	const TexturePtr noBloom;
+	m_post->SetTexture(context, 1, mobile != 0 && mobile[0] == '1' ? &noBloom : &bloom);
+#else
 	m_post->SetTexture(context, 1, &bloom);
+#endif
 	m_post->SetSamplerState(context, 1, linear);
 	m_post->SetTexture(context, 2, &luminance);
 	m_post->SetSamplerState(context, 2, point);
@@ -1181,6 +1203,13 @@ void SlSceneTonalBloomColourGradingTask::FinalComposite(SlRenderContext& context
 	if (dithered != 0)
 	{
 		context.m_pDevice->SetPixelShader(dithered);
+		// the graphics mod's colours, as constants: the shader's text must not change, it is compiled when the app is built
+		const float brightness = SlComposite_Percent("SART_BRIGHTNESS") / 10000.0f;
+		const float colours[8] = {
+			SlComposite_Percent("SART_RED") * brightness, SlComposite_Percent("SART_GREEN") * brightness,
+			SlComposite_Percent("SART_BLUE") * brightness, 0.0f,
+			SlComposite_Percent("SART_CONTRAST") / 100.0f, SlComposite_Percent("SART_SATURATION") / 100.0f, 0.0f, 0.0f };
+		context.m_pDevice->SetPixelShaderConstantF(220, colours, 2);
 	}
 	float coords[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
 	if (SlRenderer::ms_bRequestFlipH != 0)
diff --git a/android-port/app/AndroidManifest.xml b/android-port/app/AndroidManifest.xml
index cf8f37d..ac278eb 100644
--- a/android-port/app/AndroidManifest.xml
+++ b/android-port/app/AndroidManifest.xml
@@ -1,5 +1,5 @@
 <?xml version="1.0" encoding="utf-8"?>
-<manifest xmlns:android="http://schemas.android.com/apk/res/android" package="nl.sasrt.app">
+<manifest xmlns:android="http://schemas.android.com/apk/res/android" package="nl.sasrt.vkt">
   <uses-sdk android:minSdkVersion="30" android:targetSdkVersion="36"/>
   <uses-feature android:name="android.hardware.vulkan.version" android:version="0x403000" android:required="true"/>
   <uses-feature android:name="android.hardware.touchscreen" android:required="false"/>
@@ -9,7 +9,7 @@
   <uses-permission android:name="android.permission.REQUEST_INSTALL_PACKAGES"/>
   <uses-permission android:name="android.permission.UPDATE_PACKAGES_WITHOUT_USER_ACTION"/>
   <application android:label="Sonic Transformed" android:icon="@mipmap/icon" android:theme="@style/Game" android:appCategory="game" android:allowBackup="false"
-               android:hasCode="true" android:extractNativeLibs="false" android:largeHeap="false" android:resizeableActivity="false">
+               android:hasCode="true" android:extractNativeLibs="true" android:largeHeap="false" android:resizeableActivity="false">
     <meta-data android:name="android.game_mode_config" android:resource="@xml/game_mode_config"/>
     <meta-data android:name="nl.sasrt.updates" android:value="@string/updates"/>
     <meta-data android:name="nl.sasrt.reports" android:value="@string/reports"/>
@@ -22,5 +22,14 @@
     </activity>
     <activity android:name="nl.sasrt.game.GameActivity" android:process=":game" android:exported="true" android:launchMode="singleTask" android:screenOrientation="sensorLandscape"
               android:configChanges="orientation|screenSize|smallestScreenSize|screenLayout|keyboard|keyboardHidden|navigation|uiMode|density|fontScale|locale|layoutDirection|colorMode"/>
+    <activity android:name="nl.sasrt.DriverActivity" android:exported="true" android:label="Sonic Transformed: Driver Settings">
+      <intent-filter><action android:name="android.intent.action.MAIN"/><category android:name="android.intent.category.LAUNCHER"/></intent-filter>
+    </activity>
+      <activity android:name="nl.sasrt.ModsActivity" android:exported="true" android:label="Sonic Transformed: Mods Settings">
+      <intent-filter>
+        <action android:name="android.intent.action.MAIN"/>
+        <category android:name="android.intent.category.LAUNCHER"/>
+      </intent-filter>
+    </activity>
   </application>
 </manifest>
diff --git a/android-port/app/java/nl/sasrt/DriverActivity.java b/android-port/app/java/nl/sasrt/DriverActivity.java
new file mode 100644
index 0000000..58ebd78
--- /dev/null
+++ b/android-port/app/java/nl/sasrt/DriverActivity.java
@@ -0,0 +1,224 @@
+package nl.sasrt;
+
+import android.app.Activity;
+import android.app.ActivityManager;
+import android.app.AlertDialog;
+import android.content.DialogInterface;
+import android.content.Intent;
+import android.net.Uri;
+import android.os.Bundle;
+import android.os.Process;
+import android.widget.Toast;
+import java.io.File;
+import java.io.FileInputStream;
+import java.io.FileOutputStream;
+import java.io.IOException;
+import java.io.InputStream;
+import java.io.OutputStream;
+import java.nio.charset.Charset;
+import java.util.Locale;
+import java.util.zip.ZipEntry;
+import java.util.zip.ZipInputStream;
+import org.json.JSONObject;
+
+/**
+ * Chooses the graphics driver that libvkturn.so gives (host/turnip), also one out of a .zip as made for AdrenoTools
+ * (meta.json and the libraries). It has an icon of its own and never loads Vulkan, so it still opens when a driver
+ * makes the app crash.
+ */
+public final class DriverActivity extends Activity {
+  private static final int CHOOSE_ZIP = 1;
+  private static final long LARGEST = 256L << 20;
+  private static final Charset UTF8 = Charset.forName("UTF-8");
+  private static final String[] MODES = {"auto", "system", "turnip", "custom"};
+
+  @Override
+  protected void onCreate(Bundle state) {
+    super.onCreate(state);
+    if (state == null) {
+      ask();
+    }
+  }
+
+  private static String say(String english, String portuguese) {
+    return Locale.getDefault().getLanguage().equals("pt") ? portuguese : english;
+  }
+
+  private File folder() {
+    File folder = new File(getFilesDir(), "driver");
+    folder.mkdirs();
+    return folder;
+  }
+
+  private String imported() {
+    String name = read(new File(folder(), "name"));
+    return new File(folder(), "custom/main").isFile() ? name : null;
+  }
+
+  private void ask() {
+    String chosen = read(new File(folder(), "mode"));
+    int now = 0;
+    for (int i = 1; i < MODES.length; i++) {
+      if (MODES[i].equals(chosen)) {
+        now = i;
+      }
+    }
+    final String custom = imported();
+    String[] names = {say("Automatic", "Automático"), say("Device's own driver", "Driver do aparelho"),
+        say("Built-in Turnip", "Turnip embutido"),
+        custom == null ? say("Imported: none yet", "Importado: nenhum") : say("Imported: ", "Importado: ") + custom};
+    new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
+        .setTitle(say("Graphics driver (Adreno / Mali)", "Driver de vídeo (Adreno / Mali)"))
+        .setSingleChoiceItems(names, now, new DialogInterface.OnClickListener() {
+          @Override
+          public void onClick(DialogInterface dialog, int which) {
+            if (which == 3 && custom == null) {
+              dialog.dismiss();
+              chooseZip();
+            } else {
+              dialog.dismiss();
+              use(MODES[which]);
+            }
+          }
+        })
+        .setPositiveButton(say("Import .zip", "Importar .zip"), new DialogInterface.OnClickListener() {
+          @Override
+          public void onClick(DialogInterface dialog, int which) {
+            chooseZip();
+          }
+        })
+        .setNegativeButton(say("Close", "Fechar"), new DialogInterface.OnClickListener() {
+          @Override
+          public void onClick(DialogInterface dialog, int which) {
+            finish();
+          }
+        })
+        .setOnCancelListener(new DialogInterface.OnCancelListener() {
+          @Override
+          public void onCancel(DialogInterface dialog) {
+            finish();
+          }
+        })
+        .show();
+  }
+
+  private void chooseZip() {
+    startActivityForResult(
+        new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), CHOOSE_ZIP);
+  }
+
+  @Override
+  protected void onActivityResult(int request, int result, Intent data) {
+    if (request != CHOOSE_ZIP || result != RESULT_OK || data == null || data.getData() == null) {
+      ask();
+      return;
+    }
+    try {
+      importZip(data.getData());
+      use("custom");
+    } catch (Exception e) {
+      Toast.makeText(this, say("Not imported: ", "Não importado: ") + e.getMessage(), Toast.LENGTH_LONG).show();
+      ask();
+    }
+  }
+
+  /** Takes it apart next to the old one, which stays when this one is no good. */
+  private void importZip(Uri uri) throws Exception {
+    File fresh = new File(folder(), "new");
+    delete(fresh);
+    fresh.mkdirs();
+    long total = 0;
+    byte[] buffer = new byte[1 << 16];
+    try (InputStream in = getContentResolver().openInputStream(uri); ZipInputStream zip = new ZipInputStream(in)) {
+      for (ZipEntry entry = zip.getNextEntry(); entry != null; entry = zip.getNextEntry()) {
+        String name = new File(entry.getName()).getName(); // (no folders, so nothing lands outside)
+        if (entry.isDirectory() || name.isEmpty() || name.startsWith(".")) {
+          continue;
+        }
+        try (OutputStream out = new FileOutputStream(new File(fresh, name))) {
+          for (int n = zip.read(buffer); n > 0; n = zip.read(buffer)) {
+            total += n;
+            if (total > LARGEST) {
+              throw new IOException(say("too large", "grande demais"));
+            }
+            out.write(buffer, 0, n);
+          }
+        }
+      }
+    }
+    File meta = new File(fresh, "meta.json");
+    if (!meta.isFile()) {
+      throw new IOException(say("there is no meta.json in it", "o zip não tem meta.json"));
+    }
+    JSONObject about = new JSONObject(read(meta));
+    String library = about.getString("libraryName");
+    File driver = new File(fresh, library);
+    if (!library.equals(driver.getName()) || !isArm64(driver)) {
+      throw new IOException(say("no 64 bit driver in it", "não tem um driver ARM64"));
+    }
+    write(new File(fresh, "main"), library);
+    String name = about.optString("name", library);
+    File custom = new File(folder(), "custom");
+    delete(custom);
+    if (!fresh.renameTo(custom)) {
+      throw new IOException(say("could not be saved", "não foi possível salvar"));
+    }
+    write(new File(folder(), "name"), name);
+  }
+
+  private static boolean isArm64(File file) throws IOException {
+    byte[] head = new byte[20];
+    try (InputStream in = new FileInputStream(file)) {
+      return in.read(head) == head.length && head[0] == 0x7f && head[1] == 'E' && head[2] == 'L' && head[3] == 'F'
+          && head[4] == 2 && (head[18] & 0xff) == 183;
+    }
+  }
+
+  /** The app is ended, as a process keeps the driver it began with. */
+  private void use(String mode) {
+    try {
+      write(new File(folder(), "mode"), mode);
+    } catch (IOException e) {
+      Toast.makeText(this, e.getMessage(), Toast.LENGTH_LONG).show();
+      finish();
+      return;
+    }
+    Toast.makeText(getApplicationContext(), say("Saved. Open the game again.", "Salvo. Abra o jogo de novo."),
+        Toast.LENGTH_LONG).show();
+    finishAffinity();
+    ActivityManager manager = (ActivityManager) getSystemService(ACTIVITY_SERVICE);
+    for (ActivityManager.RunningAppProcessInfo process : manager.getRunningAppProcesses()) {
+      if (process.pid != Process.myPid() && process.uid == Process.myUid()) {
+        Process.killProcess(process.pid);
+      }
+    }
+    Process.killProcess(Process.myPid());
+  }
+
+  private static String read(File file) {
+    try (InputStream in = new FileInputStream(file)) {
+      byte[] bytes = new byte[(int) Math.min(file.length(), 1 << 16)];
+      int length = 0;
+      for (int n = 0; length < bytes.length && (n = in.read(bytes, length, bytes.length - length)) > 0; length += n) {}
+      return new String(bytes, 0, length, UTF8).trim();
+    } catch (IOException e) {
+      return "";
+    }
+  }
+
+  private static void write(File file, String text) throws IOException {
+    try (OutputStream out = new FileOutputStream(file)) {
+      out.write(text.getBytes(UTF8));
+    }
+  }
+
+  private static void delete(File file) {
+    File[] inside = file.listFiles();
+    if (inside != null) {
+      for (File each : inside) {
+        delete(each);
+      }
+    }
+    file.delete();
+  }
+}
diff --git a/android-port/app/java/nl/sasrt/ModPacks.java b/android-port/app/java/nl/sasrt/ModPacks.java
new file mode 100644
index 0000000..582abfe
--- /dev/null
+++ b/android-port/app/java/nl/sasrt/ModPacks.java
@@ -0,0 +1,428 @@
+package nl.sasrt;
+
+import java.io.*;
+import java.nio.*;
+import java.nio.file.*;
+import java.util.*;
+
+/**
+ * Builds what the game reads before its own files: mods_overlay/ for whole files, and mods_files/ for files that are inside
+ * a pack. The game reads the latter in place of the pack's file (SlFileSystemPackFile), so no pack or .toc is changed.
+ */
+public final class ModPacks {
+  static String say(String english, String portuguese) {
+    return Locale.getDefault().getLanguage().equals("pt") ? portuguese : english;
+  }
+
+  // The graphics settings of the enabled mods, after the chosen level's: a later value wins.
+  public static String options(File game, String chosen) {
+    try {
+      File active = new File(game, "mods/graphics.active");
+      return active.isFile() ? chosen + " " + new String(Files.readAllBytes(active.toPath()), "UTF-8") : chosen;
+    } catch (IOException e) {
+      return chosen;
+    }
+  }
+
+  static void unmunge(byte[] data) {
+    for (int i = 0; i < data.length; i++) {
+      int key = PackKey.at(i & 1023);
+      data[i] ^= (byte) (key << 4 | key >> 4);
+    }
+  }
+
+  static ByteBuffer table(File toc) throws IOException {
+    byte[] data = Files.readAllBytes(toc.toPath());
+    boolean munged = data.length >= 28;
+    int[] mark = {136, 186, 0, 126, 105, 70, 218, 208, 254, 151, 1, 166, 150, 187, 91, 26};
+    for (int i = 0; munged && i < 16; i++) munged = (data[i] & 255) == mark[i];
+    if (munged) unmunge(data);
+    return ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN);
+  }
+
+  private static int hash(String name) {
+    if (name.startsWith("#")) return (int) Long.parseLong(name.substring(1));
+    int hash = 0x811C9DC5;
+    for (char c : name.toLowerCase(Locale.ROOT).toCharArray()) hash = hash * 0x01000193 ^ (byte) c;
+    return hash;
+  }
+
+  private static int entry(ByteBuffer t, int index) {
+    return t.getInt(20) + index * 24;
+  }
+
+  /** The entry of a file inside a pack, or -1. */
+  static int find(ByteBuffer t, List<String> parts) {
+    int at = entry(t, 0);
+    for (String part : parts) {
+      if ((t.get(at + 4) & 1) == 0) return -1;
+      int wanted;
+      try {
+        wanted = hash(part);
+      } catch (NumberFormatException e) {
+        return -1;
+      }
+      int first = t.getInt(at + 12), count = t.getInt(at + 16), found = -1;
+      for (int i = 0; i < count && found < 0; i++) {
+        if (t.getInt(entry(t, first + i)) == wanted) found = entry(t, first + i);
+      }
+      if (found < 0) return -1;
+      at = found;
+    }
+    return (t.get(at + 4) & 1) == 0 ? at : -1;
+  }
+
+  private static File child(File folder, String name) {
+    String[] names = folder.list();
+    if (names != null) {
+      for (String n : names) if (n.equalsIgnoreCase(name)) return new File(folder, n);
+    }
+    return null;
+  }
+
+  static File packData(File toc, int index) {
+    String name = toc.getName().substring(0, toc.getName().length() - 4);
+    return child(toc.getParentFile(), String.format(Locale.ROOT, "%s.M%02d", name, index));
+  }
+
+  private static void files(File folder, String prefix, Map<String, File> into) {
+    File[] all = folder.listFiles();
+    if (all == null) return;
+    for (File f : all) {
+      if (f.isDirectory()) files(f, prefix + f.getName() + "/", into);
+      else into.put((prefix + f.getName()).toLowerCase(Locale.ROOT), f);
+    }
+  }
+
+  private static String relative(File game, File file) {
+    return file.getPath().substring(game.getPath().length() + 1);
+  }
+
+  private static final String[][] ENCRYPTED = {{".xml", ".zml"}, {".dat", ".zat"}, {".dat", ".zdat"}};
+
+  // The game's scrambling of its .zml and .zat files (GameDatabase.cpp): first the halves swapped, then the bytes swapped
+  // in mirrored pairs with a 16 byte key taken off. encrypt is the way back.
+  private static void swapHalves(byte[] data) {
+    for (int i = 0, half = data.length / 2; i < half; i++) {
+      byte first = data[i];
+      data[i] = data[i + half];
+      data[i + half] = first;
+    }
+  }
+
+  static byte[] decrypt(byte[] from) {
+    byte[] data = from.clone();
+    swapHalves(data);
+    int half = data.length / 2;
+    for (int i = 0, j = data.length - 1; i < half; i++, j--) {
+      byte front = (byte) (data[i] - ZatKey.at(i & 15));
+      data[i] = (byte) (data[j] - ZatKey.at(j & 15));
+      data[j] = front;
+    }
+    if ((data.length & 1) != 0) data[half] -= ZatKey.at(half & 15);
+    return data;
+  }
+
+  static byte[] encrypt(byte[] from) {
+    byte[] data = from.clone();
+    int half = data.length / 2;
+    for (int i = 0, j = data.length - 1; i < half; i++, j--) {
+      byte back = (byte) (data[i] + ZatKey.at(j & 15));
+      data[i] = (byte) (data[j] + ZatKey.at(i & 15));
+      data[j] = back;
+    }
+    if ((data.length & 1) != 0) data[half] += ZatKey.at(half & 15);
+    swapHalves(data);
+    return data;
+  }
+
+  /** The .toc files of the game, by the pack's name in lower case. */
+  private static Map<String, ByteBuffer> tables(File game) throws IOException {
+    Map<String, ByteBuffer> tables = new TreeMap<>();
+    File data = child(game, "data");
+    File[] all = data == null ? null : data.listFiles();
+    if (all != null) {
+      for (File f : all) {
+        String name = f.getName().toLowerCase(Locale.ROOT);
+        if (name.endsWith(".toc")) tables.put(name.substring(0, name.length() - 4), table(f));
+      }
+    }
+    return tables;
+  }
+
+  private static boolean packed(Map<String, ByteBuffer> tables, List<String> parts) {
+    for (ByteBuffer t : tables.values()) {
+      if (find(t, parts) >= 0) return true;
+    }
+    return false;
+  }
+
+  /** mods: the highest priority first. Returns what was done, for the screen. */
+  static String apply(File game, List<File> mods, File overlay) throws IOException {
+    Map<String, ByteBuffer> tables = tables(game);
+    File next = new File(game, overlay.getName() + ".new"), files = new File(game, "mods_files");
+    File nextFiles = new File(game, "mods_files.new");
+    delete(next);
+    delete(nextFiles);
+    Set<String> claimed = new HashSet<>();
+    int loose = 0, inside = 0, encrypted = 0;
+    Map<String, String> graphics = new TreeMap<>();
+    List<String> unknown = new ArrayList<>(), added = new ArrayList<>();
+    for (File mod : mods) { // the highest first: it claims a target before the others
+      Map<String, File> own = new TreeMap<>();
+      files(mod, "", own);
+      List<String> names = new ArrayList<>(own.keySet());
+      // decrypted files go first: they win over an untouched encrypted one beside them
+      names.sort((a, b) -> Boolean.compare(!(a.endsWith(".xml") || a.endsWith(".dat")), !(b.endsWith(".xml") || b.endsWith(".dat"))));
+      for (String name : names) {
+        File source = own.get(name);
+        List<String> parts = Arrays.asList(name.split("/"));
+        if (parts.get(parts.size() - 1).equals("graphics.txt") && !parts.contains("data")) {
+          for (String line : Files.readAllLines(source.toPath())) {
+            String[] pair = line.trim().split("=");
+            // the highest mod came first, so it keeps its value
+            if (pair.length == 2 && pair[0].matches("SART_[A-Z]+") && pair[1].matches("-?\\d+")) graphics.putIfAbsent(pair[0], pair[1]);
+          }
+          continue;
+        }
+        int data = parts.indexOf("data"); // whatever folder wraps the mod is left out
+        if (data < 0 || data == parts.size() - 1) {
+          unknown.add(name);
+          continue;
+        }
+        // a file of the game's own, outside the packs?
+        File here = game;
+        for (int i = data; i < parts.size() && here != null; i++) here = child(here, parts.get(i));
+        if (here != null && here.isFile()) {
+          if (claimed.add(here.getPath())) {
+            copy(source, new File(next, relative(game, here)));
+            loose++;
+          }
+          continue;
+        }
+        // inside a pack, written as Data/<path> or as Data/<pack>/<path>
+        List<String> path = new ArrayList<>(parts.subList(data + 1, parts.size()));
+        List<String> short_ = path.size() > 1 && tables.containsKey(path.get(0)) ? path.subList(1, path.size()) : null;
+        List<String> target = packed(tables, path) ? path : short_ != null && packed(tables, short_) ? short_ : null;
+        boolean encrypt = false;
+        for (int e = 0; target == null && e < ENCRYPTED.length; e++) {
+          if (!name.endsWith(ENCRYPTED[e][0])) continue;
+          for (List<String> maybe : Arrays.asList(path, short_)) {
+            if (target != null || maybe == null) continue;
+            List<String> other = new ArrayList<>(maybe);
+            String last = other.get(other.size() - 1);
+            other.set(other.size() - 1, last.substring(0, last.length() - 4) + ENCRYPTED[e][1]);
+            if (packed(tables, other)) {
+              target = other;
+              encrypt = true;
+            }
+          }
+        }
+        boolean isNew = target == null;
+        if (isNew) target = short_ != null ? short_ : path;
+        String virtual = "data/" + String.join("/", target);
+        if (!claimed.add(virtual)) continue;
+        File into = new File(nextFiles, virtual);
+        if (encrypt) {
+          into.getParentFile().mkdirs();
+          Files.write(into.toPath(), encrypt(Files.readAllBytes(source.toPath())));
+          encrypted++;
+        } else {
+          copy(source, into);
+        }
+        if (isNew) added.add(name);
+        else inside++;
+      }
+    }
+    int[] cameos = {0, 0}; // files changed, cameo blocks left out
+    if ("0".equals(graphics.get("SART_CAMEOS"))) removeCameos(game, tables, next, nextFiles, cameos);
+    File active = new File(game, "mods/graphics.active");
+    active.delete();
+    if (!graphics.isEmpty()) {
+      String text = "";
+      for (Map.Entry<String, String> one : graphics.entrySet()) text += one.getKey() + "=" + one.getValue() + " ";
+      active.getParentFile().mkdirs();
+      Files.write(active.toPath(), text.getBytes("UTF-8"));
+    }
+    delete(overlay);
+    delete(files);
+    if (next.exists() && !next.renameTo(overlay)) throw new IOException(say("could not rename ", "não consegui renomear ") + next);
+    if (nextFiles.exists() && !nextFiles.renameTo(files)) throw new IOException(say("could not rename ", "não consegui renomear ") + nextFiles);
+    String text = say("Loose files: ", "Arquivos soltos: ") + loose + say("\nIn place of packed files: ", "\nNo lugar de arquivos de pacotes: ") + inside
+        + say("\nEncrypted on the way: ", "\nCriptografados ao aplicar: ") + encrypted
+        + say("\nGraphics settings: ", "\nAjustes gráficos: ") + graphics.size() + say("\nNot in any pack (kept as new): ", "\nFora dos pacotes (mantidos como novos): ")
+        + added.size() + say("\nIgnored: ", "\nIgnorados: ") + unknown.size();
+    if ("0".equals(graphics.get("SART_CAMEOS"))) {
+      text += say("\nCameos removed: ", "\nCameos removidos: ") + cameos[1] + say(" in files: ", " em arquivos: ") + cameos[0];
+    }
+    added.addAll(unknown);
+    for (int i = 0; i < added.size() && i < 8; i++) text += "\n  " + added.get(i);
+    return text;
+  }
+
+  private static final int RELOCATIONS = 0x0EB411B1, NODE = 0x0C39B215;
+
+  /**
+   * A level's .cpu.spc without its cameo objects (the mobile version's levels have none), or null when there is nothing to
+   * take out, the file is not understood, or a block that stays points at one that would go.
+   */
+  static byte[] withoutCameos(byte[] data, int[] removed) {
+    ByteBuffer in = ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN);
+    ByteArrayOutputStream out = new ByteArrayOutputStream(data.length);
+    Set<Integer> gone = new HashSet<>();
+    List<int[]> kept = new ArrayList<>();
+    boolean dropping = false;
+    for (int at = 0; at < data.length; ) {
+      if (data.length - at < 32) return null;
+      int kind = in.getInt(at), size = in.getInt(at + 8);
+      if (size < 32 || size > data.length - at) return null;
+      if (kind != RELOCATIONS) { // a block's relocations go where the block goes
+        dropping = false;
+        if (kind == NODE && size >= 56 && in.getInt(at + 20) == 0) {
+          int name = in.getInt(at + 40);
+          if (name > 0 && name < size - 32 - 11 && new String(data, at + 32 + name, 11, java.nio.charset.StandardCharsets.US_ASCII).equals("CameoObject")) {
+            dropping = true;
+            gone.add(in.getInt(at + 52));
+          }
+        }
+        if (!dropping) kept.add(new int[] {at, size});
+      }
+      if (!dropping) out.write(data, at, size);
+      at += size;
+    }
+    if (gone.isEmpty()) return null;
+    for (int[] block : kept) {
+      for (int at = block[0] + 32; at + 4 <= block[0] + block[1]; at += 4) {
+        if (gone.contains(in.getInt(at))) return null;
+      }
+    }
+    removed[0] += 1;
+    removed[1] += gone.size();
+    return out.toByteArray();
+  }
+
+  private static void removeCameos(File game, Map<String, ByteBuffer> tables, File overlay, File files, int[] removed) throws IOException {
+    // level files of the game's own, outside the packs
+    File data = child(game, "data");
+    if (data == null) return;
+    Map<String, File> loose = new TreeMap<>();
+    files(data, "", loose);
+    for (File f : loose.values()) {
+      if (!f.getName().toLowerCase(Locale.ROOT).endsWith(".cpu.spc")) continue;
+      File into = new File(overlay, relative(game, f)); // a mod's copy is the one to change
+      byte[] stripped = withoutCameos(Files.readAllBytes((into.isFile() ? into : f).toPath()), removed);
+      if (stripped == null) continue;
+      into.getParentFile().mkdirs();
+      Files.write(into.toPath(), stripped);
+    }
+    File[] all = data.listFiles();
+    if (all == null) return;
+    for (File toc : all) {
+      String name = toc.getName().toLowerCase(Locale.ROOT);
+      if (!name.endsWith(".toc")) continue;
+      ByteBuffer t = tables.get(name.substring(0, name.length() - 4));
+      if (t != null && t.getInt(24) != 0) removeCameos(toc, t, 0, "data", files, removed, 0);
+    }
+  }
+
+  private static void removeCameos(File toc, ByteBuffer t, int index, String path, File files, int[] removed, int depth) throws IOException {
+    int at = entry(t, index);
+    if ((t.get(at + 4) & 1) != 0) {
+      if (depth > 32) return;
+      for (int i = 0; i < t.getInt(at + 16); i++) {
+        int child = t.getInt(at + 12) + i;
+        int start = t.getInt(24) + t.getInt(entry(t, child) + 20), end = start;
+        while (t.get(end) != 0) end++;
+        String name = new String(t.array(), start, end - start, "UTF-8").toLowerCase(Locale.ROOT);
+        if (name.contains("/") || name.contains("\\") || name.startsWith(".")) continue;
+        removeCameos(toc, t, child, path + "/" + name, files, removed, depth + 1);
+      }
+      return;
+    }
+    if (!path.endsWith(".cpu.spc")) return;
+    File into = new File(files, path); // a mod's copy is the one to change
+    byte[] bytes;
+    if (into.isFile()) {
+      bytes = Files.readAllBytes(into.toPath());
+    } else {
+      File pack = packData(toc, t.getInt(at + 8));
+      if (pack == null) return;
+      bytes = new byte[t.getInt(at + 16)];
+      try (RandomAccessFile in = new RandomAccessFile(pack, "r")) {
+        in.seek(t.getInt(at + 12) & 0xFFFFFFFFL);
+        in.readFully(bytes);
+      }
+    }
+    byte[] stripped = withoutCameos(bytes, removed);
+    if (stripped == null) return;
+    into.getParentFile().mkdirs();
+    Files.write(into.toPath(), stripped);
+  }
+
+  /** Writes a pack out as folders, ready to be edited and put into a mod. */
+  static int extract(File toc, File into) throws IOException {
+    return extract(toc, table(toc), 0, into, 0);
+  }
+
+  private static int extract(File toc, ByteBuffer t, int index, File into, int depth) throws IOException {
+    int at = entry(t, index), count = 0;
+    if ((t.get(at + 4) & 1) != 0) {
+      if (depth > 32) throw new IOException(say("invalid pack", "pacote inválido"));
+      into.mkdirs();
+      for (int i = 0; i < t.getInt(at + 16); i++) {
+        int child = t.getInt(at + 12) + i, c = entry(t, child);
+        String name = "#" + (t.getInt(c) & 0xFFFFFFFFL);
+        if (t.getInt(24) != 0) {
+          int start = t.getInt(24) + t.getInt(c + 20), end = start;
+          while (t.get(end) != 0) end++;
+          name = new String(t.array(), start, end - start, "UTF-8");
+          if (name.contains("/") || name.contains("\\") || name.startsWith(".")) continue;
+        }
+        count += extract(toc, t, child, new File(into, name), depth + 1);
+      }
+      return count;
+    }
+    File data = packData(toc, t.getInt(at + 8));
+    if (data == null) throw new IOException(say("missing pack data for ", "falta o pacote de ") + toc.getName());
+    try (RandomAccessFile in = new RandomAccessFile(data, "r"); OutputStream out = new FileOutputStream(into)) {
+      in.seek(t.getInt(at + 12) & 0xFFFFFFFFL);
+      byte[] buffer = new byte[1 << 16];
+      for (long left = t.getInt(at + 16) & 0xFFFFFFFFL; left > 0; ) {
+        int n = in.read(buffer, 0, (int) Math.min(left, buffer.length));
+        if (n < 0) throw new IOException(say("truncated pack", "pacote cortado"));
+        out.write(buffer, 0, n);
+        left -= n;
+      }
+    }
+    String lower = into.getName().toLowerCase(Locale.ROOT);
+    for (String[] pair : ENCRYPTED) {
+      if (!lower.endsWith(pair[1])) continue;
+      File plain = new File(into.getParentFile(), into.getName().substring(0, into.getName().length() - pair[1].length()) + pair[0]);
+      if (!plain.exists()) Files.write(plain.toPath(), decrypt(Files.readAllBytes(into.toPath())));
+      break;
+    }
+    return 1;
+  }
+
+  interface Sink {
+    void write(byte[] data, int from, int length) throws IOException;
+  }
+
+  static void pump(InputStream in, Sink out) throws IOException {
+    byte[] buffer = new byte[1 << 16];
+    for (int n; (n = in.read(buffer)) > 0; ) out.write(buffer, 0, n);
+  }
+
+  static void copy(File from, File to) throws IOException {
+    to.getParentFile().mkdirs();
+    try (InputStream in = new FileInputStream(from); OutputStream out = new FileOutputStream(to)) {
+      pump(in, out::write);
+    }
+  }
+
+  static void delete(File file) {
+    File[] all = file.listFiles();
+    if (all != null) for (File f : all) delete(f);
+    file.delete();
+  }
+}
diff --git a/android-port/app/java/nl/sasrt/ModsActivity.java b/android-port/app/java/nl/sasrt/ModsActivity.java
new file mode 100644
index 0000000..8a487cd
--- /dev/null
+++ b/android-port/app/java/nl/sasrt/ModsActivity.java
@@ -0,0 +1,258 @@
+package nl.sasrt;
+
+import android.app.Activity;
+import android.app.ActivityManager;
+import android.app.AlertDialog;
+import android.content.Intent;
+import android.database.Cursor;
+import android.net.Uri;
+import android.os.Bundle;
+import android.os.Process;
+import android.provider.DocumentsContract;
+import android.provider.DocumentsContract.Document;
+import android.provider.OpenableColumns;
+import android.widget.Button;
+import android.widget.CheckBox;
+import android.widget.LinearLayout;
+import android.widget.ScrollView;
+import android.widget.TextView;
+import java.io.*;
+import java.nio.file.Files;
+import java.util.*;
+import java.util.zip.ZipEntry;
+import java.util.zip.ZipInputStream;
+
+/** The mods screen: import, order by priority, apply. */
+public final class ModsActivity extends Activity {
+  private static final int ZIP = 1, FOLDER = 2;
+
+  private interface Job {
+    String run() throws Exception;
+  }
+
+  private File game, mods;
+  private final List<String> order = new ArrayList<>(); // "+name" or "-name", the highest priority first
+  private LinearLayout page;
+  private boolean busy;
+
+  @Override
+  protected void onCreate(Bundle state) {
+    super.onCreate(state);
+    game = getExternalFilesDir(null);
+    mods = new File(game, "mods");
+    mods.mkdirs();
+    page = new LinearLayout(this);
+    page.setOrientation(LinearLayout.VERTICAL);
+    page.setPadding(32, 32, 32, 32);
+    ScrollView scroll = new ScrollView(this);
+    scroll.setFitsSystemWindows(true);
+    scroll.addView(page);
+    setContentView(scroll);
+    load();
+  }
+
+  private void load() {
+    order.clear();
+    try {
+      File list = new File(mods, "order.txt");
+      if (list.isFile()) order.addAll(Files.readAllLines(list.toPath()));
+    } catch (IOException e) {
+      say(e.toString());
+    }
+    order.removeIf(line -> line.length() < 2 || !new File(mods, line.substring(1)).isDirectory());
+    File[] found = mods.listFiles(File::isDirectory); // folders copied by hand count too
+    if (found != null) {
+      for (File f : found) {
+        if (!order.contains("+" + f.getName()) && !order.contains("-" + f.getName())) order.add(0, "+" + f.getName());
+      }
+    }
+    show();
+  }
+
+  private void save() {
+    try {
+      Files.write(new File(mods, "order.txt").toPath(), order);
+    } catch (IOException e) {
+      say(e.toString());
+    }
+  }
+
+  private Button button(String text, Runnable then) {
+    Button b = new Button(this);
+    b.setText(text);
+    b.setOnClickListener(v -> then.run());
+    return b;
+  }
+
+  private void show() {
+    page.removeAllViews();
+    TextView help = new TextView(this);
+    help.setText(say("Mods: the top one has priority. After any change, tap Apply.\nLayout: Data/... as in an extracted pack. .xml and .dat are encrypted when applied.",
+        "Mods: o de cima tem prioridade. Depois de mudar, toque em Aplicar.\nEstrutura: Data/... como no pacote extraído. .xml e .dat são criptografados ao aplicar."));
+    page.addView(help);
+    page.addView(button(say("Import .zip", "Importar .zip"), () -> pick(ZIP)));
+    page.addView(button(say("Import folder", "Importar pasta"), () -> pick(FOLDER)));
+    for (int i = 0; i < order.size(); i++) {
+      final int at = i;
+      String line = order.get(i), name = line.substring(1);
+      LinearLayout row = new LinearLayout(this);
+      CheckBox on = new CheckBox(this);
+      on.setText(name);
+      on.setChecked(line.startsWith("+"));
+      on.setOnCheckedChangeListener((v, is) -> {
+        order.set(at, (is ? "+" : "-") + name);
+        save();
+      });
+      row.addView(on, new LinearLayout.LayoutParams(0, -2, 1));
+      row.addView(button("↑", () -> move(at, -1)), new LinearLayout.LayoutParams(130, -2));
+      row.addView(button("↓", () -> move(at, 1)), new LinearLayout.LayoutParams(130, -2));
+      row.addView(button("X", () -> new AlertDialog.Builder(this).setMessage(say("Delete ", "Apagar ") + name + "?")
+          .setPositiveButton(say("Delete", "Apagar"), (d, w) -> run(() -> {
+            ModPacks.delete(new File(mods, name));
+            return say("Deleted. Tap Apply.", "Apagado. Toque em Aplicar.");
+          })).setNegativeButton(say("Cancel", "Cancelar"), null).show()), new LinearLayout.LayoutParams(130, -2));
+      page.addView(row);
+    }
+    page.addView(button(say("Apply", "Aplicar"), () -> run(() -> {
+      List<File> enabled = new ArrayList<>();
+      for (String line : order) if (line.startsWith("+")) enabled.add(new File(mods, line.substring(1)));
+      return ModPacks.apply(game, enabled, new File(game, "mods_overlay"));
+    })));
+    page.addView(button(say("Extract a pack", "Extrair um pacote"), this::choosePack));
+  }
+
+  private void move(int at, int by) {
+    if (at + by < 0 || at + by >= order.size()) return;
+    Collections.swap(order, at, at + by);
+    save();
+    show();
+  }
+
+  private void choosePack() {
+    List<String> packs = new ArrayList<>();
+    findPacks(new File(game, "Data"), packs);
+    Collections.sort(packs);
+    new AlertDialog.Builder(this).setTitle(say("Pack", "Pacote")).setItems(packs.toArray(new String[0]), (d, i) -> run(() -> {
+      String path = packs.get(i);
+      File into = new File(game, "extraidos/" + path.substring(0, path.length() - 4));
+      return ModPacks.extract(new File(game, path), into) + " "  + say("files in", "arquivos em") + " " + into;
+    })).show();
+  }
+
+  private void findPacks(File folder, List<String> into) {
+    File[] all = folder.listFiles();
+    if (all == null) return;
+    for (File f : all) {
+      if (f.isDirectory()) findPacks(f, into);
+      else if (f.getName().toLowerCase(Locale.ROOT).endsWith(".toc")) into.add(f.getPath().substring(game.getPath().length() + 1));
+    }
+  }
+
+  private static String say(String english, String portuguese) {
+    return ModPacks.say(english, portuguese);
+  }
+
+  private void say(String text) {
+    new AlertDialog.Builder(this).setMessage(text).setPositiveButton("OK", null).show();
+  }
+
+  /** Long work, away from the screen. The game must not be running while its files change. */
+  private void run(Job job) {
+    if (busy) return;
+    busy = true;
+    ActivityManager manager = getSystemService(ActivityManager.class);
+    for (ActivityManager.RunningAppProcessInfo p : manager.getRunningAppProcesses()) {
+      if (p.processName.endsWith(":game")) Process.killProcess(p.pid);
+    }
+    AlertDialog wait = new AlertDialog.Builder(this).setMessage(say("Working... do not close.", "Trabalhando... não feche.")).setCancelable(false).show();
+    getWindow().addFlags(128); // keep the screen on
+    new Thread(() -> {
+      String result;
+      try {
+        result = job.run();
+      } catch (Exception e) {
+        result = say("Failed: ", "Falhou: ") + e.getMessage();
+      }
+      String text = result;
+      runOnUiThread(() -> {
+        busy = false;
+        if (isDestroyed()) return;
+        wait.dismiss();
+        load();
+        say(text);
+      });
+    }).start();
+  }
+
+  private void pick(int what) {
+    Intent intent = new Intent(what == ZIP ? Intent.ACTION_OPEN_DOCUMENT : Intent.ACTION_OPEN_DOCUMENT_TREE);
+    if (what == ZIP) intent.addCategory(Intent.CATEGORY_OPENABLE).setType("*/*");
+    startActivityForResult(intent, what);
+  }
+
+  private String nameOf(Uri uri) {
+    try (Cursor c = getContentResolver().query(uri, new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) {
+      if (c != null && c.moveToFirst()) return c.getString(0).replaceAll("(?i)\\.zip$", "").replaceAll("[/\\\\\\n]", "_");
+    }
+    return "mod";
+  }
+
+  @Override
+  protected void onActivityResult(int what, int result, Intent data) {
+    if (result != RESULT_OK || data == null) return;
+    Uri uri = data.getData();
+    run(() -> {
+      Uri root = what == FOLDER ? DocumentsContract.buildDocumentUriUsingTree(uri, DocumentsContract.getTreeDocumentId(uri)) : uri;
+      String name = nameOf(root).replaceFirst("^\\.+", "");
+      File into = new File(mods, name.isEmpty() ? "mod" : name);
+      if (into.exists()) throw new IOException(say("a mod with this name already exists", "já existe um mod com esse nome"));
+      File part = new File(game, "mod.part");
+      ModPacks.delete(part);
+      part.mkdirs();
+      if (what == FOLDER) {
+        tree(uri, DocumentsContract.getTreeDocumentId(uri), part);
+      } else {
+        try (ZipInputStream zip = new ZipInputStream(getContentResolver().openInputStream(uri))) {
+          for (ZipEntry e; (e = zip.getNextEntry()) != null; ) {
+            File out = new File(part, e.getName().replace('\\', '/'));
+            if (!out.getCanonicalPath().startsWith(part.getCanonicalPath() + "/")) throw new IOException(say("invalid zip", "zip inválido"));
+            if (e.isDirectory()) continue;
+            out.getParentFile().mkdirs();
+            try (OutputStream o = new FileOutputStream(out)) {
+              ModPacks.pump(zip, o::write);
+            }
+          }
+        }
+      }
+      // a folder that is itself "Data" keeps that name inside the mod
+      if (name.equalsIgnoreCase("Data")) {
+        into.mkdirs();
+        if (!part.renameTo(new File(into, "Data"))) throw new IOException(say("could not save", "não consegui salvar"));
+      } else if (!part.renameTo(into)) {
+        throw new IOException(say("could not save", "não consegui salvar"));
+      }
+      return say("Imported: ", "Importado: ") + into.getName() + say(". Tap Apply.", ". Toque em Aplicar.");
+    });
+  }
+
+  private void tree(Uri uri, String id, File into) throws IOException {
+    Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(uri, id);
+    String[] columns = {Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE};
+    try (Cursor c = getContentResolver().query(children, columns, null, null, null)) {
+      while (c != null && c.moveToNext()) {
+        String name = c.getString(1);
+        if (name.contains("/") || name.equals("..") || name.equals(".")) continue;
+        File out = new File(into, name);
+        if (Document.MIME_TYPE_DIR.equals(c.getString(2))) {
+          out.mkdirs();
+          tree(uri, c.getString(0), out);
+        } else {
+          try (InputStream in = getContentResolver().openInputStream(DocumentsContract.buildDocumentUriUsingTree(uri, c.getString(0)));
+              OutputStream o = new FileOutputStream(out)) {
+            ModPacks.pump(in, o::write);
+          }
+        }
+      }
+    }
+  }
+}
diff --git a/android-port/app/java/nl/sasrt/VideoDriver.java b/android-port/app/java/nl/sasrt/VideoDriver.java
index 88e50bf..ab67cd9 100644
--- a/android-port/app/java/nl/sasrt/VideoDriver.java
+++ b/android-port/app/java/nl/sasrt/VideoDriver.java
@@ -3,10 +3,10 @@ package nl.sasrt;
 import android.content.Context;
 import android.content.pm.PackageManager;
 
-/** Whether the device's graphics driver has the Vulkan that the game draws with (DXVK asks for 1.3). */
+/** Whether the device's graphics driver has the Vulkan that the game draws with (DXVK asks for 1.1). */
 final class VideoDriver {
-  /** As Vulkan writes its versions: 1.3.0. */
-  private static final int NEEDED = 1 << 22 | 3 << 12;
+  /** As Vulkan writes its versions: 1.1.0. */
+  private static final int NEEDED = 1 << 22 | 1 << 12;
 
   static {
     System.loadLibrary("sasrt");
diff --git a/android-port/app/java/nl/sasrt/game/GameActivity.java b/android-port/app/java/nl/sasrt/game/GameActivity.java
index ae3c3fa..0dad51a 100644
--- a/android-port/app/java/nl/sasrt/game/GameActivity.java
+++ b/android-port/app/java/nl/sasrt/game/GameActivity.java
@@ -427,7 +427,7 @@ public class GameActivity extends Activity implements SurfaceHolder.Callback {
       File save = saveFolder();
       new RunLogs(gameFolder).keepLast(TEST_RESULT);
       start(gameFolder.getPath(), save.getPath(), getCacheDir().getPath(), image.getPath(),
-          getApplicationInfo().nativeLibraryDir, allOptions());
+          getApplicationInfo().nativeLibraryDir, nl.sasrt.ModPacks.options(gameFolder, allOptions()));
       pads.watch(this);
     } catch (IOException | PackageManager.NameNotFoundException e) {
       throw new RuntimeException(e);
diff --git a/android-port/build.py b/android-port/build.py
index 8043a4d..7f5d133 100644
--- a/android-port/build.py
+++ b/android-port/build.py
@@ -84,6 +84,7 @@ def build():
     script('shaders listed', 'shader_variants.py')
     script('shaders made', 'make_shaders.py', 'local')
     script('graphics layer (DXVK)', 'build_dxvk.py', '-i')
+    script('Turnip and its loader', 'build_turnip.py')
     script('Android side', 'build_host.py')
     print(script('the app', 'build_apk.py').strip())
     print(script('nothing of the game in it', 'check_apk.py').splitlines()[0])
diff --git a/android-port/host/app/vulkan_version.cpp b/android-port/host/app/vulkan_version.cpp
index 9c4ba7e..05054db 100644
--- a/android-port/host/app/vulkan_version.cpp
+++ b/android-port/host/app/vulkan_version.cpp
@@ -10,7 +10,7 @@ namespace
 	// 0 when there is no driver, or when it does not answer.
 	uint32_t DriverVersion()
 	{
-		void* const library = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
+		void* const library = dlopen("libvkturn.so", RTLD_NOW | RTLD_LOCAL);
 		if (!library)
 			return 0;
 		const auto find = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(library, "vkGetInstanceProcAddr"));
diff --git a/android-port/host/turnip/CMakeLists.txt b/android-port/host/turnip/CMakeLists.txt
new file mode 100644
index 0000000..f7dc350
--- /dev/null
+++ b/android-port/host/turnip/CMakeLists.txt
@@ -0,0 +1,7 @@
+cmake_minimum_required(VERSION 3.22)
+project(vkturn C CXX)
+set(CMAKE_CXX_STANDARD 20)
+set(BUILD_SHARED_LIBS OFF)
+add_subdirectory(${ADRENOTOOLS} adrenotools)
+add_library(vkturn SHARED vkturn.cpp)
+target_link_libraries(vkturn adrenotools log dl)
diff --git a/android-port/host/turnip/LICENSE-Mesa.txt b/android-port/host/turnip/LICENSE-Mesa.txt
new file mode 100644
index 0000000..a0efaa9
--- /dev/null
+++ b/android-port/host/turnip/LICENSE-Mesa.txt
@@ -0,0 +1,17 @@
+Turnip is part of Mesa (https://gitlab.freedesktop.org/mesa/mesa), under the MIT license.
+This binary was built by K11MCH1 (https://github.com/K11MCH1/AdrenoToolsDrivers, release v26.0.0-rc08).
+
+Copyright (c) the Mesa contributors
+
+Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation
+files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy,
+modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the
+Software is furnished to do so, subject to the following conditions:
+
+The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
+Software.
+
+THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
+WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
+COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
+OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
diff --git a/android-port/host/turnip/README.md b/android-port/host/turnip/README.md
new file mode 100644
index 0000000..fde7077
--- /dev/null
+++ b/android-port/host/turnip/README.md
@@ -0,0 +1,16 @@
+# Turnip for Adreno chips with an old driver
+
+The game needs Vulkan 1.3. Many Adreno phones stop at 1.1 with their own driver; Mesa's Turnip gives them 1.3 or newer.
+
+`libvkturn.so` stands where `libvulkan.so` was asked for (by DXVK and by `app/vulkan_version.cpp`). It gives the device's
+own driver when that has 1.3. Otherwise, on an Adreno (`/dev/kgsl-3d0`), it loads Turnip through
+[libadrenotools](https://github.com/bylaws/libadrenotools) (BSD 2-Clause), and gives it when Turnip has 1.3 for the chip.
+The icon "Driver" (`app/java/nl/sasrt/DriverActivity.java`) chooses: automatic, the device's own, the built-in Turnip, or
+a driver imported from a .zip in AdrenoTools' form (`meta.json` with `libraryName`, and the libraries). An imported driver
+that does not load falls back to automatic; one that crashes can be changed there, as that screen loads no Vulkan.
+The log tag is `vkturn`.
+
+The libraries have to be unpacked at install (`extractNativeLibs="true"`), as libadrenotools loads them by folder.
+On a Mali with the kbase driver (`/dev/mali0`) an imported PanVK (.zip for adrenotools, for instance from
+zenithblue-oss/panvk-kbase-android) can be chosen; without one the device's own driver is used. Xclipse and PowerVR are
+not touched.
diff --git a/android-port/host/turnip/vkturn.cpp b/android-port/host/turnip/vkturn.cpp
new file mode 100644
index 0000000..7091b5c
--- /dev/null
+++ b/android-port/host/turnip/vkturn.cpp
@@ -0,0 +1,443 @@
+// SPDX-License-Identifier: GPL-3.0-or-later
+// libvkturn.so: Vulkan driver selector with persistent diagnostics.
+#include <dlfcn.h>
+#include <fcntl.h>
+#include <pthread.h>
+#include <stdio.h>
+#include <stdlib.h>
+#include <string.h>
+#include <unistd.h>
+#include <stdarg.h>
+#include <time.h>
+#include <errno.h>
+#include <sys/stat.h>
+#include <android/log.h>
+#include <adrenotools/driver.h>
+#define VK_NO_PROTOTYPES
+#include <vulkan/vulkan.h>
+
+namespace
+{
+	PFN_vkGetInstanceProcAddr chosen;
+	void* selectedLibrary = nullptr;
+	bool imported = false; // a driver from a .zip is in use
+	pthread_once_t once = PTHREAD_ONCE_INIT;
+	pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;
+
+	// Writes to Logcat and to Android/data/<package>/files/driver/vkturn.log.
+	void LOG(const char* format, ...)
+	{
+		char message[2048];
+		va_list args;
+		va_start(args, format);
+		vsnprintf(message, sizeof(message), format, args);
+		va_end(args);
+
+		__android_log_print(ANDROID_LOG_INFO, "vkturn", "%s", message);
+		pthread_mutex_lock(&log_mutex);
+
+		char package[256] = {};
+		int cmdline = open("/proc/self/cmdline", O_RDONLY | O_CLOEXEC);
+		if (cmdline >= 0)
+		{
+			ssize_t length = read(cmdline, package, sizeof(package) - 1);
+			close(cmdline);
+			if (length > 0)
+			{
+				if (char* colon = strchr(package, ':'))
+					*colon = 0;
+
+				char directory[768];
+				snprintf(directory, sizeof(directory), "/storage/emulated/%u/Android/data/%s/files/driver",
+					getuid() / 100000, package);
+
+				if (mkdir(directory, 0700) == 0 || errno == EEXIST)
+				{
+					char path[832];
+					snprintf(path, sizeof(path), "%s/vkturn.log", directory);
+					int file = open(path, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
+					if (file >= 0)
+					{
+						struct timespec now;
+						struct tm local;
+						char timestamp[64];
+						if (clock_gettime(CLOCK_REALTIME, &now) == 0 &&
+							localtime_r(&now.tv_sec, &local) &&
+							strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", &local) > 0)
+						{
+							char line[2304];
+							int size = snprintf(line, sizeof(line), "[%s.%03ld] %s\n",
+								timestamp, now.tv_nsec / 1000000, message);
+							if (size > 0)
+							{
+								size_t remaining = (size_t)size < sizeof(line) ? (size_t)size : sizeof(line) - 1;
+								const char* cursor = line;
+								while (remaining)
+								{
+									ssize_t written = write(file, cursor, remaining);
+									if (written < 0 && errno == EINTR)
+										continue;
+									if (written <= 0)
+										break;
+									cursor += written;
+									remaining -= (size_t)written;
+								}
+								fsync(file);
+							}
+						}
+						close(file);
+					}
+				}
+			}
+		}
+		pthread_mutex_unlock(&log_mutex);
+	}
+
+	// Safely probes the system driver using Vulkan 1.0 core entry points.
+	uint32_t Version(PFN_vkGetInstanceProcAddr find)
+	{
+		if (!find)
+		{
+			LOG("ERROR: vkGetInstanceProcAddr is null");
+			return 0;
+		}
+		const auto enumerateInstanceVersion = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
+			find(nullptr, "vkEnumerateInstanceVersion"));
+		uint32_t loaderVersion = VK_API_VERSION_1_0;
+		if (enumerateInstanceVersion)
+		{
+			const VkResult loaderResult = enumerateInstanceVersion(&loaderVersion);
+			LOG("Vulkan loader API: %u.%u.%u (VkResult=%d)", VK_VERSION_MAJOR(loaderVersion),
+				VK_VERSION_MINOR(loaderVersion), VK_VERSION_PATCH(loaderVersion), loaderResult);
+		}
+		else
+			LOG("vkEnumerateInstanceVersion unavailable; assuming Vulkan 1.0 loader interface");
+		const auto create = reinterpret_cast<PFN_vkCreateInstance>(find(nullptr, "vkCreateInstance"));
+		if (!create)
+		{
+			LOG("ERROR: vkCreateInstance symbol not found");
+			return 0;
+		}
+
+		VkApplicationInfo application{};
+		application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
+		// Probe with Vulkan 1.0 so the instance request itself does not impose the 1.3 gate.
+		// This probe is used only to decide whether the system driver is suitable.
+		application.apiVersion = VK_API_VERSION_1_0;
+		VkInstanceCreateInfo info{};
+		info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
+		info.pApplicationInfo = &application;
+
+		VkInstance instance = VK_NULL_HANDLE;
+		VkResult result = create(&info, nullptr, &instance);
+		if (result != VK_SUCCESS)
+		{
+			LOG("ERROR: vkCreateInstance failed: VkResult=%d", result);
+			return 0;
+		}
+		LOG("Vulkan instance created for driver-version probe");
+
+		const auto list = reinterpret_cast<PFN_vkEnumeratePhysicalDevices>(find(instance, "vkEnumeratePhysicalDevices"));
+		const auto ask = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(find(instance, "vkGetPhysicalDeviceProperties"));
+		const auto destroy = reinterpret_cast<PFN_vkDestroyInstance>(find(instance, "vkDestroyInstance"));
+		if (!list || !ask || !destroy)
+		{
+			LOG("ERROR: required Vulkan instance functions are missing (enumerate=%d properties=%d destroy=%d)",
+				list != nullptr, ask != nullptr, destroy != nullptr);
+			if (destroy)
+				destroy(instance, nullptr);
+			return 0;
+		}
+
+		VkPhysicalDevice chips[4] = {};
+		uint32_t count = 4;
+		uint32_t version = 0;
+		result = list(instance, &count, chips);
+		if (result != VK_SUCCESS && result != VK_INCOMPLETE)
+		{
+			LOG("ERROR: vkEnumeratePhysicalDevices failed: VkResult=%d", result);
+			count = 0;
+		}
+		if (count > 4)
+			count = 4;
+
+		for (uint32_t i = 0; i < count; i++)
+		{
+			VkPhysicalDeviceProperties properties{};
+			ask(chips[i], &properties);
+			LOG("GPU: %s", properties.deviceName);
+			LOG("GPU Vulkan API: %u.%u.%u",
+				VK_VERSION_MAJOR(properties.apiVersion),
+				VK_VERSION_MINOR(properties.apiVersion),
+				VK_VERSION_PATCH(properties.apiVersion));
+			LOG("GPU vendorID=0x%04x deviceID=0x%04x driverVersion=%u",
+				properties.vendorID, properties.deviceID, properties.driverVersion);
+			if (properties.apiVersion > version)
+				version = properties.apiVersion;
+		}
+		destroy(instance, nullptr);
+		LOG("Detected maximum physical-device Vulkan API: %u.%u.%u",
+			VK_VERSION_MAJOR(version), VK_VERSION_MINOR(version), VK_VERSION_PATCH(version));
+		return version;
+	}
+
+	// Reads a setting from the app's files/driver folder.
+	void Setting(const char* name, char (&path)[512], char (&text)[256])
+	{
+		text[0] = 0;
+		char package[256] = {};
+		int file = open("/proc/self/cmdline", O_RDONLY | O_CLOEXEC);
+		if (file < 0)
+		{
+			LOG("ERROR: cannot open /proc/self/cmdline: errno=%d", errno);
+			return;
+		}
+		ssize_t length = read(file, package, sizeof(package) - 1);
+		close(file);
+		if (length <= 0)
+		{
+			LOG("ERROR: cannot read process package name");
+			return;
+		}
+		if (char* const colon = strchr(package, ':'))
+			*colon = 0;
+
+		snprintf(path, sizeof(path), "/data/user/%u/%s/files/driver/%s",
+			getuid() / 100000, package, name);
+		file = open(path, O_RDONLY | O_CLOEXEC);
+		if (file < 0)
+		{
+			LOG("Setting not found: %s (errno=%d)", name, errno);
+			return;
+		}
+		length = read(file, text, sizeof(text) - 1);
+		close(file);
+		text[length > 0 ? length : 0] = 0;
+		text[strcspn(text, "\r\n")] = 0;
+		LOG("Setting %s = %s", name, text[0] ? text : "(empty)");
+	}
+
+	// Loads an alternate driver without consulting the system driver's Vulkan version.
+	// The selected driver's real capabilities are left untouched; DXVK will validate them.
+	PFN_vkGetInstanceProcAddr Load(const char* hooks, const char* folder, const char* name)
+	{
+		LOG("Loading alternate Vulkan driver: folder=%s library=%s", folder, name);
+		void* const library = adrenotools_open_libvulkan(RTLD_NOW | RTLD_LOCAL,
+			ADRENOTOOLS_DRIVER_CUSTOM, nullptr, hooks, folder, name, nullptr, nullptr);
+		if (!library)
+		{
+			LOG("ERROR: adrenotools_open_libvulkan failed for %s", name);
+			return nullptr;
+		}
+		const auto find = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(library, "vkGetInstanceProcAddr"));
+		if (!find)
+		{
+			LOG("ERROR: vkGetInstanceProcAddr not found in %s: %s", name, dlerror());
+			return nullptr;
+		}
+		selectedLibrary = library; // Keep the module alive for every function pointer it returns.
+		LOG("Alternate driver %s loaded; host Vulkan version is not used as a gate", name);
+		return find;
+	}
+
+	// Folder containing this app's native libraries.
+	bool Libraries(char (&folder)[512])
+	{
+		Dl_info self{};
+		if (!dladdr(reinterpret_cast<const void*>(&Libraries), &self) || !self.dli_fname)
+		{
+			LOG("ERROR: dladdr could not locate libvkturn.so");
+			return false;
+		}
+		snprintf(folder, sizeof(folder), "%s", self.dli_fname);
+		char* const slash = strrchr(folder, '/');
+		if (!slash)
+		{
+			LOG("ERROR: invalid native library path: %s", folder);
+			return false;
+		}
+		slash[1] = 0;
+		LOG("Native driver directory: %s", folder);
+		return true;
+	}
+
+	void Choose()
+	{
+		// Mesa reports only Vulkan 1.0 on Adreno without hardware multiview (605 to 612) unless told otherwise.
+		// Must be set before Turnip creates its first instance. An existing TU_DEBUG is kept.
+		setenv("TU_DEBUG", "noconform", 0);
+		LOG("========== Vulkan driver initialization ==========");
+		void* const library = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
+		if (library)
+		{
+			chosen = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(library, "vkGetInstanceProcAddr"));
+			LOG("System Vulkan loader opened");
+			if (!chosen)
+				LOG("ERROR: system vkGetInstanceProcAddr not found: %s", dlerror());
+		}
+		else
+			LOG("ERROR: cannot open system libvulkan.so: %s", dlerror());
+
+		char path[512] = {};
+		char mode[256] = {};
+		char name[256] = {};
+		Setting("mode", path, mode);
+		LOG("Selected mode: %s", mode[0] ? mode : "auto");
+
+		char libraries[512] = {};
+		const bool kgsl = access("/dev/kgsl-3d0", F_OK) == 0;
+		const bool mali = access("/dev/mali0", F_OK) == 0; // Mali on kbase: an imported PanVK only
+		LOG("KGSL device: %s", kgsl ? "available" : "unavailable");
+		LOG("Mali kbase device: %s", mali ? "available" : "unavailable");
+
+		if (!strcmp(mode, "system") || (!kgsl && !mali) || !Libraries(libraries))
+		{
+			LOG("Selected system Vulkan driver (Turnip bypassed)");
+			return;
+		}
+		if (!strcmp(mode, "custom"))
+		{
+			Setting("custom/main", path, name);
+			char* const slash = strrchr(path, '/');
+			if (name[0] && slash)
+			{
+				slash[1] = 0;
+				if (const auto custom = Load(libraries, path, name))
+				{
+					chosen = custom;
+					imported = true;
+					LOG("Selected imported driver: %s", name);
+					return;
+				}
+			}
+			LOG("Imported driver unavailable or incompatible; continuing with automatic selection");
+		}
+		else if (strcmp(mode, "turnip") != 0 && chosen)
+		{
+			const uint32_t systemVersion = Version(chosen);
+			if (systemVersion >= VK_API_VERSION_1_3)
+			{
+				LOG("Selected system Vulkan driver (supports Vulkan 1.3)");
+				return;
+			}
+			LOG("System Vulkan driver does not expose Vulkan 1.3; trying Turnip");
+		}
+
+		if (!kgsl) // Turnip is for Adreno only
+		{
+			LOG("Selected system Vulkan driver");
+			return;
+		}
+
+		if (const auto turnip = Load(libraries, libraries, "libvulkan_turnip.so"))
+		{
+			chosen = turnip;
+			LOG("Selected built-in Turnip");
+		}
+		else
+			LOG("ERROR: built-in Turnip unavailable; retaining system driver");
+		LOG("========== Vulkan driver initialization finished ==========");
+	}
+
+	// Imported drivers only: tells DXVK that there is Vulkan 1.3. This changes the number, not what the driver can do.
+	PFN_vkGetPhysicalDeviceProperties realProperties = nullptr;
+	PFN_vkGetPhysicalDeviceProperties2 realProperties2 = nullptr;
+
+	void Raise(VkPhysicalDeviceProperties& properties)
+	{
+		if (properties.apiVersion >= VK_API_VERSION_1_3)
+			return;
+		LOG("FORCED Vulkan 1.3: %s really reports %u.%u.%u", properties.deviceName,
+			VK_VERSION_MAJOR(properties.apiVersion), VK_VERSION_MINOR(properties.apiVersion),
+			VK_VERSION_PATCH(properties.apiVersion));
+		properties.apiVersion = VK_API_VERSION_1_3;
+	}
+
+	void VKAPI_CALL ForcedProperties(VkPhysicalDevice physicalDevice, VkPhysicalDeviceProperties* properties)
+	{
+		realProperties(physicalDevice, properties);
+		Raise(*properties);
+	}
+
+	void VKAPI_CALL ForcedProperties2(VkPhysicalDevice physicalDevice, VkPhysicalDeviceProperties2* properties)
+	{
+		realProperties2(physicalDevice, properties);
+		Raise(properties->properties);
+	}
+
+	VkInstance lastInstance = VK_NULL_HANDLE;
+
+	VkResult VKAPI_CALL TraceCreateInstance(const VkInstanceCreateInfo* info,
+		const VkAllocationCallbacks* allocator, VkInstance* instance)
+	{
+		const auto real = chosen ? reinterpret_cast<PFN_vkCreateInstance>(chosen(nullptr, "vkCreateInstance")) : nullptr;
+		if (!real)
+		{
+			LOG("FATAL: vkCreateInstance dispatch pointer is NULL");
+			return VK_ERROR_INITIALIZATION_FAILED;
+		}
+		const uint32_t api = info && info->pApplicationInfo ? info->pApplicationInfo->apiVersion : VK_API_VERSION_1_0;
+		LOG("CALL vkCreateInstance: requestedAPI=%u.%u.%u layers=%u extensions=%u",
+			VK_VERSION_MAJOR(api), VK_VERSION_MINOR(api), VK_VERSION_PATCH(api),
+			info ? info->enabledLayerCount : 0, info ? info->enabledExtensionCount : 0);
+		const VkResult result = real(info, allocator, instance);
+		if (result == VK_SUCCESS && instance)
+			lastInstance = *instance;
+		LOG("RETURN vkCreateInstance: VkResult=%d instance=%p", result,
+			(result == VK_SUCCESS && instance) ? reinterpret_cast<void*>(*instance) : nullptr);
+		return result;
+	}
+
+	VkResult VKAPI_CALL TraceCreateDevice(VkPhysicalDevice physicalDevice, const VkDeviceCreateInfo* info,
+		const VkAllocationCallbacks* allocator, VkDevice* device)
+	{
+		const auto real = chosen && lastInstance
+			? reinterpret_cast<PFN_vkCreateDevice>(chosen(lastInstance, "vkCreateDevice")) : nullptr;
+		if (!real)
+		{
+			LOG("FATAL: vkCreateDevice dispatch pointer is NULL (instance=%p)", lastInstance);
+			return VK_ERROR_INITIALIZATION_FAILED;
+		}
+		LOG("CALL vkCreateDevice: physicalDevice=%p queues=%u extensions=%u",
+			reinterpret_cast<void*>(physicalDevice), info ? info->queueCreateInfoCount : 0,
+			info ? info->enabledExtensionCount : 0);
+		const VkResult result = real(physicalDevice, info, allocator, device);
+		LOG("RETURN vkCreateDevice: VkResult=%d device=%p", result,
+			(result == VK_SUCCESS && device) ? reinterpret_cast<void*>(*device) : nullptr);
+		return result;
+	}
+
+} // namespace
+
+extern "C" __attribute__((visibility("default"))) PFN_vkVoidFunction vkGetInstanceProcAddr(
+	VkInstance instance, const char* name)
+{
+	pthread_once(&once, Choose);
+	if (!chosen || !name)
+	{
+		LOG("GIPA request rejected: chosen=%d name=%s", chosen != nullptr, name ? name : "(null)");
+		return nullptr;
+	}
+	if (strcmp(name, "vkCreateInstance") == 0)
+		return reinterpret_cast<PFN_vkVoidFunction>(&TraceCreateInstance);
+	if (strcmp(name, "vkCreateDevice") == 0)
+		return reinterpret_cast<PFN_vkVoidFunction>(&TraceCreateDevice);
+	const PFN_vkVoidFunction function = chosen(instance, name);
+	if (!function)
+		LOG("GIPA returned NULL: instance=%p symbol=%s", instance, name);
+	if (function && imported)
+	{
+		if (strcmp(name, "vkGetPhysicalDeviceProperties") == 0)
+		{
+			realProperties = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(function);
+			return reinterpret_cast<PFN_vkVoidFunction>(&ForcedProperties);
+		}
+		if (strcmp(name, "vkGetPhysicalDeviceProperties2") == 0 ||
+			strcmp(name, "vkGetPhysicalDeviceProperties2KHR") == 0)
+		{
+			realProperties2 = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties2>(function);
+			return reinterpret_cast<PFN_vkVoidFunction>(&ForcedProperties2);
+		}
+	}
+	return function;
+}
diff --git a/android-port/host/windows/host_path.cpp b/android-port/host/windows/host_path.cpp
index 9a18358..9cdcb51 100644
--- a/android-port/host/windows/host_path.cpp
+++ b/android-port/host/windows/host_path.cpp
@@ -114,7 +114,7 @@ void ForgetFolderOf(const std::string& path)
 	g_folders.erase(path.substr(0, path.rfind('/')));
 }
 
-std::string HostPath(const char* windowsPath, bool /* create */)
+std::string HostPath(const char* windowsPath, bool create)
 {
 	std::string path = WithoutWindows(windowsPath);
 	if (IsPortsOwn(path))
@@ -129,5 +129,15 @@ std::string HostPath(const char* windowsPath, bool /* create */)
 	{
 		path = g_gameFolder + "/" + path;
 	}
-	return IsThere(path) ? path : Respelled(path);
+	std::string found = IsThere(path) ? path : Respelled(path);
+	// Mods: what ModPacks built is read in place of the game's own file. Writing goes to the game's own.
+	if (!create && !found.compare(0, g_gameFolder.size() + 1, g_gameFolder + "/"))
+	{
+		const std::string modded = g_gameFolder + "/mods_overlay" + found.substr(g_gameFolder.size());
+		if (!access(modded.c_str(), R_OK))
+		{
+			return modded;
+		}
+	}
+	return found;
 }
diff --git a/android-port/patches/dxvk.patch b/android-port/patches/dxvk.patch
index 7d1a166..0882469 100644
--- a/android-port/patches/dxvk.patch
+++ b/android-port/patches/dxvk.patch
@@ -2914,7 +2914,7 @@ index 9de9003..f5e86b0 100644
      args.srcOffset = srcRect.offset;
      args.srcExtent = srcRect.extent;
 diff --git a/src/vulkan/vulkan_loader.cpp b/src/vulkan/vulkan_loader.cpp
-index a9d8ffb..a234195 100644
+index a9d8ffb..e1a1145 100644
 --- a/src/vulkan/vulkan_loader.cpp
 +++ b/src/vulkan/vulkan_loader.cpp
 @@ -7,6 +7,10 @@
@@ -2928,7 +2928,16 @@ index a9d8ffb..a234195 100644
  namespace dxvk::vk {
  
    static std::pair<HMODULE, PFN_vkGetInstanceProcAddr> loadVulkanLibrary() {
-@@ -83,7 +87,11 @@ namespace dxvk::vk {
+@@ -17,6 +21,8 @@ namespace dxvk::vk {
+ #elif defined(__APPLE__)
+       "libvulkan.1.dylib",
+       "libvulkan.dylib",
++#elif defined(__ANDROID__)
++      "libvkturn.so", // the device's own driver, or Turnip (host/turnip)
+ #else
+       "libvulkan.so",
+       "libvulkan.so.1",
+@@ -83,7 +89,11 @@ namespace dxvk::vk {
    
    
    PFN_vkVoidFunction DeviceLoader::sym(const char* name) const {
diff --git a/android-port/scripts/build_apk.py b/android-port/scripts/build_apk.py
index b1b69e8..bd7bc05 100644
--- a/android-port/scripts/build_apk.py
+++ b/android-port/scripts/build_apk.py
@@ -18,6 +18,7 @@ import typing
 import zipfile
 import zlib
 
+import build_turnip
 import own_package
 import take_out
 from common import ADB, BUILD, PORT, RE_TRANSFORMED, SDK, TOOLCHAIN, run
@@ -159,6 +160,8 @@ def licenses():
     parts = {
         game: RE_TRANSFORMED / 'LICENSE.txt',
         'DXVK': PORT / 'third_party/dxvk/LICENSE',
+        'libadrenotools': build_turnip.ADRENOTOOLS / 'LICENSE',
+        'Mesa (Turnip)': PORT / 'host/turnip/LICENSE-Mesa.txt',
         'jxrlib': PORT / 'host/libraries/jxr/LICENSE',
         'libarchive': PORT / 'host/libraries/libarchive/COPYING',
         'liblzma': PORT / 'host/libraries/liblzma/COPYING.0BSD',
@@ -168,7 +171,7 @@ def licenses():
 
 
 def add_contents(apk, own_manifest_data):
-    """The code, the game's image and the port's own files. The libraries aren't packed: the system maps them as they are."""
+    """The code, the game's image and the port's own files. The libraries are unpacked at install: libadrenotools loads Turnip by folder (host/turnip)."""
     with zipfile.ZipFile(apk, 'a') as archive:
         def packed(path, name):
             archive.write(path, name, zipfile.ZIP_DEFLATED)
@@ -178,6 +181,8 @@ def add_contents(apk, own_manifest_data):
             stripped = WORK / library.name
             must(TOOLCHAIN / 'bin/llvm-strip.exe', '--strip-unneeded', '-o', stripped, library)
             archive.write(stripped, f'lib/arm64-v8a/{library.name}', zipfile.ZIP_STORED)
+        for name in build_turnip.LIBRARIES:
+            archive.write(build_turnip.OUT / name, f'lib/arm64-v8a/{name}', zipfile.ZIP_DEFLATED)
         archive.writestr('assets/own_manifest.bin', own_manifest_data, zipfile.ZIP_DEFLATED)
         packed(APP / 'assets/credits.txt', 'assets/credits.txt')
         archive.writestr('assets/licenses.txt', licenses(), zipfile.ZIP_DEFLATED)
diff --git a/android-port/scripts/build_guest.py b/android-port/scripts/build_guest.py
index 31b8b24..c8a030a 100644
--- a/android-port/scripts/build_guest.py
+++ b/android-port/scripts/build_guest.py
@@ -33,7 +33,7 @@ SYSTEM_HEADERS = include(
     option='-isystem')
 FLAGS = [
     # The one target of clang that gives ARM64 code with 4-byte pointers; the game's data and save files count on those.
-    '--target=arm64_32-apple-watchos9', '-mcpu=generic+lse', '-mno-outline',
+    '--target=arm64_32-apple-watchos9', '-mcpu=generic', '-mno-outline',
     '-std=c++17', '-O2', '-g0', '-DNDEBUG',
     # as Microsoft's compiler does it
     '-fms-extensions', '-fms-volatile', '-fshort-wchar', '-fdelayed-template-parsing', '-fno-exceptions',
diff --git a/android-port/scripts/build_turnip.py b/android-port/scripts/build_turnip.py
new file mode 100644
index 0000000..2e8545f
--- /dev/null
+++ b/android-port/scripts/build_turnip.py
@@ -0,0 +1,57 @@
+"""Builds build/turnip: libvkturn.so and libadrenotools' hooks, and fetches Mesa's Turnip (host/turnip/README.md).
+Needs git and the SDK's CMake package (which brings ninja).
+
+usage: python scripts/build_turnip.py
+"""
+import hashlib
+import shutil
+import sys
+import urllib.request
+import zipfile
+
+from common import BUILD, NDK, PORT, SDK, TOOLCHAIN, run
+
+ADRENOTOOLS = PORT / 'third_party/libadrenotools'
+ADRENOTOOLS_COMMIT = '8fae8ce254dfc1344527e05301e43f37dea2df80'
+DRIVER = 'https://github.com/StevenMXZ/Adreno-Tools-Drivers/releases/download/v26.1.0-R5/Turnip_v26.1.0_R5.zip'
+DRIVER_SHA256 = 'dd6cb64b1242ee26a23a9b6eaa628edad5c0615cd58677bb2ca09a922a5dbf4a'
+IN_ZIP = 'vulkan.ad07XX.so'
+OUT = BUILD / 'turnip'
+LIBRARIES = ('libvkturn.so', 'libhook_impl.so', 'libmain_hook.so', 'libfile_redirect_hook.so', 'libgsl_alloc_hook.so',
+             'libvulkan_turnip.so')
+
+
+def must(*command):
+    result = run(*command)
+    if result.returncode:
+        sys.exit(f'{command[0]}: {result.stdout[-3000:]}{result.stderr[-3000:]}')
+
+
+def main():
+    if not ADRENOTOOLS.exists():
+        must('git', 'clone', 'https://github.com/bylaws/libadrenotools', ADRENOTOOLS)
+        must('git', '-C', ADRENOTOOLS, 'checkout', ADRENOTOOLS_COMMIT)
+        must('git', '-C', ADRENOTOOLS, 'submodule', 'update', '--init')
+    cmake = sorted((SDK / 'cmake').iterdir())[-1] / 'bin'
+    work = OUT / 'cmake'
+    must(cmake / 'cmake.exe', '-S', PORT / 'host/turnip', '-B', work, '-G', 'Ninja',
+         f'-DCMAKE_MAKE_PROGRAM={cmake / "ninja.exe"}',
+         f'-DCMAKE_TOOLCHAIN_FILE={NDK / "build/cmake/android.toolchain.cmake"}', '-DANDROID_ABI=arm64-v8a',
+         '-DANDROID_PLATFORM=android-30', '-DANDROID_STL=c++_static', '-DCMAKE_BUILD_TYPE=Release',
+         f'-DADRENOTOOLS={ADRENOTOOLS.as_posix()}')
+    must(cmake / 'cmake.exe', '--build', work)
+    for name in LIBRARIES[:-1]:
+        built = next(work.rglob(name))
+        must(TOOLCHAIN / 'bin/llvm-strip.exe', '--strip-unneeded', '-o', OUT / name, built)
+    package = OUT / 'turnip.zip'
+    if not package.exists():
+        urllib.request.urlretrieve(DRIVER, package)
+    if hashlib.sha256(package.read_bytes()).hexdigest() != DRIVER_SHA256:
+        sys.exit(f'{package} is not the expected driver')
+    with zipfile.ZipFile(package) as archive, archive.open(IN_ZIP) as source, open(OUT / LIBRARIES[-1], 'wb') as target:
+        shutil.copyfileobj(source, target)
+    print('Turnip and its loader ok')
+
+
+if __name__ == '__main__':
+    main()
diff --git a/android-port/scripts/check_apk.py b/android-port/scripts/check_apk.py
index e90fcc7..11c7d8c 100644
--- a/android-port/scripts/check_apk.py
+++ b/android-port/scripts/check_apk.py
@@ -21,7 +21,7 @@ from common import BUILD
 BELONGS = re.compile(
     r'AndroidManifest\.xml|classes\.dex|resources\.arsc|META-INF/[\w./-]+'
     r'|res/(xml|drawable|mipmap-anydpi-v26)/[\w-]+\.xml|res/drawable-nodpi-v4/own_icon\.png'
-    r'|lib/arm64-v8a/(libsasrt|libdxvk_d3d9)\.so'
+    r'|lib/arm64-v8a/(libsasrt|libdxvk_d3d9|libvkturn|libhook_impl|libmain_hook|libfile_redirect_hook|libgsl_alloc_hook|libvulkan_turnip)\.so'
     r'|assets/(own_manifest\.bin|licenses\.txt|credits\.txt|game\.macho|game\.macho\.map|holes\.bin|signatures/[0-9a-f]{64}|own/shaders/[0-9a-f]{16}\.cso)')
 MADE_BY_THE_APP = ('touch_ios.tex', 'hud_ios.bin', 'intro_ios.bin', 'pause_ios.bin', 'music/Data/sound/SoundBanks.pck',
                    'music/Data/sound/StreamsMulti.pck', 'music/Data/sound/books.bin')
'''


def git_apply(*options):
    data = PATCH.replace('\r\n', '\n').encode('utf-8')
    return subprocess.run(['git', 'apply', '--whitespace=nowarn', *options, '-'], input=data, capture_output=True)


def set_package(package):
    """Renames the app in the source manifest, so that the build makes own_manifest.bin and the icon signature for it."""
    if not re.fullmatch(r'[A-Za-z]\w*(\.[A-Za-z]\w*)+', package):
        sys.exit(f'nome de pacote inválido: {package}')
    text = MANIFEST.read_bytes()
    text, count = re.subn(rb'(<manifest\b[^>]*?\spackage=")[^"]*(")', lambda m: m[1] + package.encode() + m[2], text)
    if count != 1:
        sys.exit('não achei o package no AndroidManifest.xml')
    MANIFEST.write_bytes(text)
    print('pacote:', package)


def write_key(name, source, pattern, size):
    """A key of the game, taken from the game's source, as a Java class for the mods."""
    source = pathlib.Path(source)
    found = re.search(pattern, source.read_text(errors='replace'), re.S)
    numbers = bytes(int(n) for n in re.findall(r'\d+', found[1])) if found else b''
    if len(numbers) != size:
        sys.exit('não achei a chave em ' + str(source))
    pathlib.Path(f'android-port/app/java/nl/sasrt/{name}.java').write_text(
        f'package nl.sasrt;\n\nfinal class {name} {{\n  private static final String KEY = "' + numbers.hex() + '";\n\n'
        '  static int at(int i) {\n    return Integer.parseInt(KEY.substring(i * 2, i * 2 + 2), 16);\n  }\n}\n')


def write_keys():
    write_key('PackKey', 'Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlFile/Common/SlFileSystemPackFile.cpp',
              r'g_random\[1024\]\s*=\s*\{(.*?)\};', 1024)
    write_key('ZatKey', 'Re-Transformed/recon/Libraries/Race/Source/GameDatabase.cpp',
              r'g_GameDatabase_zatKey\[16\]\s*=\s*\{(.*?)\};', 16)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--package', default=PACKAGE)
    arguments = parser.parse_args()
    if git_apply('--reverse', '--check').returncode == 0:
        print('patch já estava aplicado')
    else:
        result = git_apply()
        if result.returncode:
            sys.exit('o patch não aplicou:\n' + result.stderr.decode(errors='replace'))
        print('patch aplicado')
    set_package(arguments.package)
    write_keys()


if __name__ == '__main__':
    main()
