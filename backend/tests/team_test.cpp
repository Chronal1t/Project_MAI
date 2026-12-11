#include "auth.h"
#include "controllers.h"
#include "tasks.h"
#include "tags.h"
#include "graph.h"
#include "importer.h"
#include "exporter.h"
#include <iostream>

using namespace std;

int main() {
    Router r;
    r.add("GET","/api/tasks",handleGetTasks); r.add("POST","/api/tasks",handlePostTasks);
    r.add("GET","/api/tasks/stats",handleGetTaskStats); r.add("GET","/api/graph",handleGraph);
    r.add("GET","/api/tags",handleTags); r.add("POST","/api/tags",handleTags);
    r.add("GET","/api/task-tags",handleTaskTags); r.add("POST","/api/task-tags",handleTaskTags);
    r.add("GET","/api/dependencies",handleDependencies); r.add("POST","/api/dependencies",handleDependencies);
    r.add("GET","/api/tasks/export",handleExportTasks); r.add("POST","/api/tasks/import",handleImportTasks);
    r.addPrefix("GET","/api/tasks/",handleGetTask); r.addPrefix("PUT","/api/tasks/",handlePutTask);
    r.addPrefix("PATCH","/api/tasks/",handlePatchTaskStatus); r.addPrefix("DELETE","/api/tasks/",handleDeleteTask);
    int passed=0,total=0;
    auto check=[&](const string& name,bool ok){++total;if(ok)++passed;cout<<(ok?"[OK] ":"[FAIL] ")<<name<<'\n';};
    auto req=[&](string method,string path,string cookie="",string body="",string team="",string type="application/x-www-form-urlencoded",string user=""){
        HttpRequest q; q.method=method;auto pos=path.find('?');q.path=path.substr(0,pos);if(pos!=string::npos)q.query=path.substr(pos+1);q.body=body;
        q.headers["content-type"]=type;q.headers["cookie"]=cookie;q.headers["host"]="localhost:8080";
        if(!team.empty())q.headers["x-workspace-team"]=team;
        if(!user.empty())q.headers["x-workspace-user"]=user;
        return dispatchAuthenticated(r,q);
    };
    auto reg=[&](string name){auto res=req("POST","/api/auth/register","","username="+name+"&password=LongPassword123!");string c=res.headers["Set-Cookie"];return c.substr(0,c.find(';'));};
    auto contains=[](const HttpResponse& res,const string& value){return res.body.find(value)!=string::npos;};
    auto code=[](const HttpResponse& res){auto pos=res.body.find("\"code\":\"");return pos==string::npos?string():res.body.substr(pos+8,24);};
    string a=reg("alice"),b=reg("bob"),c=reg("charlie");
    check("Three accounts",!a.empty()&&!b.empty()&&!c.empty());
    check("Anonymous team denied",req("GET","/api/team").statusCode==401);
    check("Initially no team",req("GET","/api/team",a).body=="{\"team\":null}");
    check("Invalid team name",req("POST","/api/team",a,"name=+").statusCode==400);
    check("Invalid code",req("POST","/api/team/join",b,"code=abc").statusCode==400);
    check("Personal task before team",req("POST","/api/tasks",a,"name=PrivateAlice&priority=1").statusCode==201);
    auto created=req("POST","/api/team",a,"name=Project");string invite=code(created);
    check("Create team",created.statusCode==201&&invite.size()==24&&contains(created,"\"id\":1"));
    check("Second team forbidden",req("POST","/api/team",a,"name=Other").statusCode==409);
    check("Unknown team code",req("POST","/api/team/join",b,"code=000000000000000000000000").statusCode==404);
    check("Nonmember cannot read",req("GET","/api/tasks",b,"","1").statusCode==403);
    check("Nonmember cannot create",req("POST","/api/tasks",b,"name=Intruder&priority=1","1").statusCode==403);
    check("Invalid workspace header",req("GET","/api/tasks",a,"","-1").statusCode==400);
    check("Join team",req("POST","/api/team/join",b,"code="+invite).statusCode==200);
    check("Both members visible",contains(req("GET","/api/team",a),"\"username\":\"bob\""));
    check("Duplicate join denied",req("POST","/api/team/join",b,"code="+invite).statusCode==409);
    auto other=req("POST","/api/team",c,"name=Other");string otherCode=code(other);
    check("Unique code and ID",other.statusCode==201&&otherCode.size()==24&&otherCode!=invite&&contains(other,"\"id\":2"));
    check("Other team inaccessible",req("GET","/api/tasks",a,"","2").statusCode==403);
    check("Other team cannot see code",!contains(req("GET","/api/team",c),invite));
    check("Personal task still private",contains(req("GET","/api/tasks",a),"PrivateAlice")&&req("GET","/api/tasks",b).body=="[]");
    auto task=req("POST","/api/tasks",a,"name=Shared&priority=1","1");
    check("Team task unassigned",task.statusCode==201&&contains(task,"\"ownerId\":null")&&contains(task,"\"teamId\":1"));
    check("Shared task visible to member",contains(req("GET","/api/tasks/1",b,"","1"),"Shared"));
    check("Team excluded from personal list",!contains(req("GET","/api/tasks",a),"Shared"));
    check("Team ID cannot be injected into form",req("POST","/api/tasks",a,"name=Spoof&priority=1&teamId=2","1").statusCode==400);
    check("Member can edit",req("PUT","/api/tasks/1",b,"name=SharedEdited&priority=2","1").statusCode==200);
    check("Assign member",contains(req("POST","/api/team/assign",a,"taskId=1&userId=2","1"),"\"ownerId\":2"));
    check("Assignee filter combined",contains(req("GET","/api/tasks?assignee=2&priority=2",a,"","1"),"SharedEdited"));
    check("Unassigned filter",req("GET","/api/tasks?assignee=none",a,"","1").body=="[]");
    check("Assignee filter invalid on personal",req("GET","/api/tasks?assignee=2",a).statusCode==400);
    check("Outsider assignment denied",req("POST","/api/team/assign",a,"taskId=1&userId=3","1").statusCode==403);
    check("Personal assignment denied",req("POST","/api/team/assign",a,"taskId=1&userId=2").statusCode==403);
    check("Unassign",contains(req("POST","/api/team/assign",b,"taskId=1&userId=0","1"),"\"ownerId\":null"));
    check("Shared tag",req("POST","/api/tags",b,"name=SharedTag","1").statusCode==201);
    check("Shared tag link",req("POST","/api/task-tags",a,"taskId=1&tagId=1","1").statusCode==201);
    check("Personal tag isolated",req("GET","/api/tags",b).body=="[]");
    check("Second shared task",req("POST","/api/tasks",b,"name=Dependent&priority=1","1").statusCode==201);
    check("Foreign personal task not found in team",req("POST","/api/dependencies",a,"taskId=2&dependsOnId=999","1").statusCode==404);
    check("Shared dependency",req("POST","/api/dependencies",a,"taskId=2&dependsOnId=1","1").statusCode==201);
    check("Shared cycle blocked",req("POST","/api/dependencies",b,"taskId=1&dependsOnId=2","1").statusCode==409);
    check("Shared completion blocked",req("PATCH","/api/tasks/2/status",b,"status=true","1").statusCode==409);
    check("First completion",req("PATCH","/api/tasks/1/status",a,"status=true","1").statusCode==200);
    check("Second completion by another member",req("PATCH","/api/tasks/2/status",b,"status=true","1").statusCode==200);
    check("Shared reopen blocked",req("PATCH","/api/tasks/1/status",a,"status=false","1").statusCode==409);
    check("Shared stats",contains(req("GET","/api/tasks/stats",b,"","1"),"\"done\":2"));
    check("Shared graph",contains(req("GET","/api/graph",b,"","1"),"Dependent"));
    check("Personal graph isolated",!contains(req("GET","/api/graph",a),"Dependent"));
    auto ex=req("GET","/api/tasks/export?format=json",b,"","1");
    check("Team export contains links and tags",ex.statusCode==200&&contains(ex,"SharedTag")&&contains(ex,"\"dependsOn\":[1]")&&!contains(ex,"PrivateAlice"));
    check("Outsider export denied",req("GET","/api/tasks/export?format=json",c,"","1").statusCode==403);
    check("Team import ignores foreign ownership",req("POST","/api/tasks/import",a,"[{\"name\":\"Imported\",\"priority\":1,\"ownerId\":3,\"teamId\":2}]","1","application/json").statusCode==201&&contains(req("GET","/api/tasks/3",a,"","1"),"\"ownerId\":null")&&contains(req("GET","/api/tasks/3",a,"","1"),"\"teamId\":1"));
    check("Invalid stale user",req("GET","/api/tasks",a,"","1","application/x-www-form-urlencoded","2").statusCode==409);
    check("Assign before leave",req("POST","/api/team/assign",b,"taskId=3&userId=1","1").statusCode==200);
    check("Wrong leave ID",req("POST","/api/team/leave",a,"teamId=2").statusCode==409);
    check("Leave team",req("POST","/api/team/leave",a,"teamId=1").body=="{\"team\":null}");
    check("Former member denied",req("GET","/api/tasks",a,"","1").statusCode==403);
    check("Team tasks remain, assignment removed",contains(req("GET","/api/tasks/3",b,"","1"),"\"ownerId\":null"));
    check("Personal data preserved after leave",contains(req("GET","/api/tasks/1",a),"PrivateAlice"));
    check("Remaining member list",!contains(req("GET","/api/team",b),"alice"));
    check("Cannot assign departed member",req("POST","/api/team/assign",b,"taskId=3&userId=1","1").statusCode==403);
    check("Equal rights deletion",req("DELETE","/api/tasks/1",b,"","1").statusCode==200);
    check("Deletion clears tags and links",req("GET","/api/task-tags",b,"","1").body=="[]"&&req("GET","/api/dependencies",b,"","1").body=="[]");
    check("Last member leaves",req("POST","/api/team/leave",b,"teamId=1").statusCode==200);
    check("Old code retired",req("POST","/api/team/join",a,"code="+invite).statusCode==404);
    check("New team ID not reused",contains(req("POST","/api/team",a,"name=New"),"\"id\":3"));
    check("New team empty",req("GET","/api/tasks",a,"","3").body=="[]");
    check("Other team unaffected",contains(req("GET","/api/team",c),otherCode));
    check("Default workspace untouched",taskCount==0);
    cout<<"Team: "<<passed<<'/'<<total<<'\n';return passed==total?0:1;
}
