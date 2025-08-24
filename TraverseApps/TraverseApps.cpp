#include <OS.h>
#include <Application.h>
#include <Roster.h>
#include <Message.h>
#include <Entry.h>
#include <Messenger.h>
#include <List.h>
#include <String.h>
#include <StringList.h>
#include <stdio.h>
#include <map>


bool Write(BMessenger &);

int indent = 0;

struct SuiteHandler {
	const char *name;
	void (*WriteProperties)(BMessenger &);
	const char *list[4];
};

#define HandlersMap std::map<BString, SuiteHandler>
HandlersMap handlers;


void Indent()
{
	for (int i = 0; i < indent; i++) {
		printf("\t");
	}
}

void WriteString(const char *str)
{
	printf("\"%s\"", str);
}

void WriteError(status_t res)
{
	switch (res) {
	case B_TIMED_OUT: printf("<TIME OUT>"); break;
	case B_NAME_NOT_FOUND: printf("<NOT FOUND>"); break;
	default: printf("<ERROR>");
	};
}

status_t GetInt32(int32 &val, BMessenger &obj, BMessage &spec)
{
	status_t res;
	BMessage reply;
	if ((res = obj.SendMessage(&spec, &reply, 1000000, 1000000)) != B_OK) return res;
	if ((res = reply.FindInt32("result", &val)) != B_OK) return res;
	return res;
}

status_t GetString(BString &val, BMessenger &obj, BMessage &spec)
{
	status_t res;
	BMessage reply;
	if ((res = obj.SendMessage(&spec, &reply, 1000000, 1000000)) != B_OK) return res;
	if ((res = reply.FindString("result", &val)) != B_OK) return res;
	return res;
}

status_t GetMessenger(BMessenger &val, BMessenger &obj, BMessage &spec)
{
	status_t res;
	BMessage reply;
	if ((res = obj.SendMessage(&spec, &reply, 1000000, 1000000)) != B_OK) return res;
	if ((res = reply.FindMessenger("result", &val)) != B_OK) return res;
	return res;
}

status_t GetRect(BRect &val, BMessenger &obj, BMessage &spec)
{
	status_t res;
	BMessage reply;
	if ((res = obj.SendMessage(&spec, &reply, 1000000, 1000000)) != B_OK) return res;
	if ((res = reply.FindRect("result", &val)) != B_OK) return res;
	return res;
}

void WriteStringProp(BMessenger &obj, const char *field)
{
	BMessage spec;
	BString str;
	status_t res;
	spec.what = B_GET_PROPERTY;
	spec.AddSpecifier(field);
	if ((res = GetString(str, obj, spec)) != B_OK) {
		WriteError(res);
	} else {
		WriteString(str);
	}
}

void WriteRectProp(BMessenger &obj, const char *field)
{
	BMessage spec;
	BRect rect;
	status_t res;
	spec.what = B_GET_PROPERTY;
	spec.AddSpecifier(field);
	if ((res = GetRect(rect, obj, spec)) != B_OK) {
		WriteError(res);
	} else {
		printf("(%g, %g, %g, %g)", rect.left, rect.top, rect.right, rect.bottom);
	}
}

BStringList GetSuites(BMessenger &obj)
{
	BMessage spec, reply;
	BStringList suites;
	status_t res;
	spec = BMessage(B_GET_SUPPORTED_SUITES);
	if (
		((res = obj.SendMessage(&spec, &reply, 1000000, 1000000)) != B_OK)
	) {
		Indent(); WriteError(res);
	} else {
		reply.FindStrings("suites", &suites);
	}
	return suites;
}

void WriteList(BMessenger &target, const char *specifier)
{
	status_t res;
	int32 count;

	indent++;
	BMessage spec(B_COUNT_PROPERTIES);
	spec.AddSpecifier(specifier);
	
	if ((res = GetInt32(count, target, spec)) != B_OK) {
		Indent(); WriteError(res); printf("\n");
	} else {
		for (int32 i = 0; i < count; i++) {
			Indent(); printf("%d: ", i);
			spec = BMessage(B_GET_PROPERTY);
			spec.AddSpecifier(specifier, i);
			BMessenger child;
			if ((res = GetMessenger(child, target, spec)) != B_OK) {
				WriteError(res); printf("\n");
			} else {
				Write(child);
			}
		}
	}
	indent--;
}

void WriteView(BMessenger &view)
{
	WriteStringProp(view, "InternalName"); printf(", ");
	WriteRectProp(view, "Frame");
}

void WriteWindow(BMessenger &wnd)
{
	WriteStringProp(wnd, "InternalName"); printf(", ");
	WriteStringProp(wnd, "Title"); printf(", ");
	WriteRectProp(wnd, "Frame");
}

void WriteApp(BMessenger &app)
{
	app_info info;
	be_roster->GetRunningAppInfo(app.Team(), &info);
	WriteString(info.signature);
}

bool Write(BMessenger &target)
{
	BStringList suites = GetSuites(target);
	int count = suites.CountStrings();
	int first, last;
	bool handled = false;

	for (int i = 0; i < count; i++) {
		HandlersMap::iterator match = handlers.find(suites.StringAt(i));
		if (match != handlers.end()) {
			if (!handled) {
				handled = true;
				printf("%s((\"%s\"), ", match->second.name, suites.Join("\", \"").String());
				first = i;
			} else {
				printf(", ");
			}
			match->second.WriteProperties(target);
			last = i;
		}
	}
	if (!handled) return false;
	printf(")\n");

	for (int i = first; i <= last; i++) {
		HandlersMap::iterator match = handlers.find(suites.StringAt(i));
		if (match != handlers.end()) {
			const char **properties = match->second.list;
			for (int j = 0; properties[j] != NULL; j++) {
				WriteList(target, properties[j]);
			}
		}
	}

	return true;
}

int main()
{
	BApplication application("application/x-vnd.Test-App");

	handlers["suite/vnd.Be-application"] = (SuiteHandler){"BApplication", WriteApp, {"Window", NULL}};
	handlers["suite/vnd.Be-window"] = (SuiteHandler){"BWindow", WriteWindow, {"View", NULL}};
	handlers["suite/vnd.Be-view"] = (SuiteHandler){"BView", WriteView, {"View", NULL}};

	BList appList;
	BMessenger app;
	be_roster->GetAppList(&appList);
	for (int i = 0; i < appList.CountItems(); i++) {
		team_id team = (team_id)(intptr_t)appList.ItemAt(i);
		if (team != be_app->Team()) {
			app = BMessenger(NULL, team);
			if (!Write(app)) {
				printf("BApplication((), ");
				WriteApp(app);
				printf(")\n");
			}
		}
	}
	return 0;
}
