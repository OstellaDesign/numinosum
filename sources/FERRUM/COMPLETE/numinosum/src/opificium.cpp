#include "studio_tools.h"
#include <QSaveFile>
#include <QJsonDocument>
#include <QDataStream>
#include <QTextStream>
#include <unordered_map>
#include <cstring>
#include <QStringConverter>
using namespace numinosum;
namespace {
using V=QVector3D;
using Id=quint32;
quint64 edge(Id a,Id b){return (quint64(std::min(a,b))<<32)|std::max(a,b);}
struct Mesh {
    std::vector<V> vertices,normals;
    std::vector<Id> indices;
    int defects=0;
    V minimum{2,2,2},maximum{-2,-2,-2};
    void extract(const Field& field,const NuminosumCanvas::Finish& style,int step,int shell){
        int n=(field.side-1)/step+1;const int plane=n*n,volume=plane*n;
        auto position=[=](Id i){
            return (V(i%n,(i/n)%n,i/plane)*float(step)+V(.5,.5,.5))*(2.f/field.side)-V(1,1,1);
        };
        std::vector<float> density(volume,-.0001f);
        for(int z=1;z<n-1;++z)for(int y=1;y<n-1;++y)for(int x=1;x<n-1;++x){
            Id i=x+n*y+plane*z;auto p=position(i);
            if(p.x()<style.cutX || p.y()<style.cutY || p.z()<style.cutZ)continue;
            float v=field.density[step*(x+field.side*(y+field.side*z))]-style.threshold;
            density[i]=std::abs(v)<.000001f?.000001f:v;
        }
        if(shell){
            std::vector<char> inner(volume),next(volume);
            for(int i=0;i<volume;++i)inner[i]=density[i]>0;
            for(int j=0;j<shell;++j){
                for(int i=plane;i<volume-plane;++i)
                    next[i]=inner[i]&&inner[i-1]&&inner[i+1]&&inner[i-n]&&inner[i+n]&&inner[i-plane]&&inner[i+plane];
                next.swap(inner);
            }
            for(int i=0;i<volume;++i)if(inner[i])density[i]=-density[i];
        }
        std::unordered_map<quint64,Id> lookup;
        auto vertex=[&](int a,int b){
            auto tag=edge(a,b);auto [it,fresh]=lookup.emplace(tag,Id(vertices.size()));
            if(fresh){
                float t=std::clamp(density[a]/(density[a]-density[b]),.001f,.999f);
                auto p=position(a)*(1-t)+position(b)*t;
                for(int j=0;j<3;++j){minimum[j]=std::min(minimum[j],p[j]);maximum[j]=std::max(maximum[j],p[j]);}
                vertices.push_back(p);normals.emplace_back();
            }
            return it->second;
        };
        auto triangle=[&](Id a,Id b,Id c,V outside){
            auto normal=V::crossProduct(vertices[b]-vertices[a],vertices[c]-vertices[a]);
            if(V::dotProduct(normal,outside)<0){std::swap(b,c);normal=-normal;}
            indices.insert(indices.end(),{a,b,c});
            for(Id i:{a,b,c})normals[i]+=normal;
        };
        const int cycle[]={1,n+1,n,n+plane,plane,plane+1,1};
        const int farCorner=1+n+plane;
        for(int z=0;z<n-1;++z)for(int y=0;y<n-1;++y)for(int x=0;x<n-1;++x){
            int i=x+n*y+plane*z;int count=(density[i]>0)+(density[i+farCorner]>0);
            for(int j=0;j<6;++j)count+=density[i+cycle[j]]>0;
            if(!count || count==8)continue;
            for(int j=0;j<6;++j){
                int in[4],out[4],a=0,b=0;
                for(int k:{i,i+cycle[j],i+cycle[j+1],i+farCorner}){
                    if(density[k]>0)in[a++]=k;else out[b++]=k;
                }
                if(!a||!b)continue;
                V away=position(out[0])-position(in[0]);
                if(a==1 || b==1){
                    int u=a==1?in[0]:out[0];auto v=a==1?out:in;
                    triangle(vertex(u,v[0]),vertex(u,v[1]),vertex(u,v[2]),away);
                }else{
                    Id l=vertex(in[0],out[0]),r=vertex(in[1],out[1]);
                    triangle(l,vertex(in[0],out[1]),r,away);
                    triangle(l,r,vertex(in[1],out[0]),away);
                }
            }
        }
        // QVector3D::normalize treats very small triangles as zero.
        for(auto& normal:normals){
            float length=std::sqrt(V::dotProduct(normal,normal));
            if(length>0)normal=normal/length;
        }
        lookup.clear();
        struct Incidence{int uses=0,balance=0;};
        std::unordered_map<quint64,Incidence> edges;
        for(int j=0;j<int(indices.size());++j){
            Id a=indices[j],b=indices[j%3==2?j-2:j+1];auto& e=edges[edge(a,b)];
            e.uses++;e.balance+=a<b?1:-1;
        }
        for(const auto& item:edges)defects+=item.second.uses!=2 || item.second.balance!=0;
    }
    bool write(QIODevice& file,QString type)const{
        if(type=="obj"){
            QTextStream out(&file);out.setRealNumberPrecision(9);
            for(auto v:vertices)out<<"v "<<v.x()<<" "<<v.y()<<" "<<v.z()<<"\n";
            for(size_t j=0;j<indices.size();j+=3)out<<"f "<<indices[j]+1<<" "<<indices[j+1]+1<<" "<<indices[j+2]+1<<"\n";
            out.flush();return out.status()==QTextStream::Ok;
        }
        QDataStream out(&file);out.setByteOrder(QDataStream::LittleEndian);
        out.setFloatingPointPrecision(QDataStream::SinglePrecision);
        auto xyz=[&](V p){out<<p.x()<<p.y()<<p.z();};
        if(type=="stl"){
            out.writeRawData(QByteArray(80,0).data(),80);out<<Id(indices.size()/3);
            for(size_t j=0;j<indices.size();j+=3){
                auto a=vertices[indices[j]],b=vertices[indices[j+1]],c=vertices[indices[j+2]];
                auto normal=V::crossProduct(b-a,c-a);
                auto length=std::sqrt(V::dotProduct(normal,normal));
                xyz(length>0?normal/length:normal);xyz(a*50);xyz(b*50);xyz(c*50);out<<quint16(0);
            }
        }else{
            int nv=int(vertices.size()),ni=int(indices.size()),length=nv*24+ni*4;
            auto array=[](V v){return QJsonArray{v.x(),v.y(),v.z()};};
            QJsonObject doc{
                {"asset",QJsonObject{{"version","2.0"},{"generator","NUMINOSUM"}}},
                {"scene",0},{"scenes",QJsonArray{QJsonObject{{"nodes",QJsonArray{0}}}}},
                {"nodes",QJsonArray{QJsonObject{{"mesh",0}}}},
                {"meshes",QJsonArray{QJsonObject{{"primitives",QJsonArray{QJsonObject{
                    {"attributes",QJsonObject{{"POSITION",0},{"NORMAL",1}}},{"indices",2}}}}}}},
                {"buffers",QJsonArray{QJsonObject{{"byteLength",length}}}},
                {"bufferViews",QJsonArray{
                    QJsonObject{{"buffer",0},{"byteLength",nv*12}},
                    QJsonObject{{"buffer",0},{"byteOffset",nv*12},{"byteLength",nv*12}},
                    QJsonObject{{"buffer",0},{"byteOffset",nv*24},{"byteLength",ni*4}}}},
                {"accessors",QJsonArray{
                    QJsonObject{{"bufferView",0},{"componentType",5126},{"type","VEC3"},{"count",nv},{"min",array(minimum)},{"max",array(maximum)}},
                    QJsonObject{{"bufferView",1},{"componentType",5126},{"type","VEC3"},{"count",nv}},
                    QJsonObject{{"bufferView",2},{"componentType",5125},{"type","SCALAR"},{"count",ni}}}}
            };
            auto bytes=QJsonDocument(doc).toJson(QJsonDocument::Compact);
            while(bytes.size()%4)bytes.append(' ');
            out<<Id(0x46546c67)<<Id(2)<<Id(28+bytes.size()+length)<<Id(bytes.size())<<Id(0x4e4f534a);
            out.writeRawData(bytes.constData(),int(bytes.size()));out<<Id(length)<<Id(0x004e4942);
            for(auto p:vertices)xyz(p);
            for(auto p:normals)xyz(p);
            for(Id i:indices)out<<i;
        }
        return out.status()==QDataStream::Ok;
    }
};
}
void ArchitectusStudio::buildForge(QVBoxLayout* l){
    sectionTitle(l,"PRINT");
    resolution=choice(l,{"Current viewport","Full HD · 1920 × 1080","4K · 3840 × 2160","8K · 7680 × 4320"},{},"Print size");
    action(l,"Render PNG",[this]{screenshot();},Primary)->setToolTip("A print carries the active scene and its keys, and reopens here.");
    auto r=labelled(l,"Scene");r->setSpacing(2);
    r->setStretchFactor(action(r,"Open…",[this]{openRecipe(QFileDialog::getOpenFileName(this,"Open scene or cloud",{},"NUMINOSUM (*.json *.png *.ply)"));}),1);
    r->setStretchFactor(action(r,"Save…",[this]{
        QString file=QFileDialog::getSaveFileName(this,"Save scene","numinosum.json","Scene (*.json)");
        if(file.isEmpty())return;
        QJsonObject obj=scene();obj["shots"]=shots;obj["frames"]=shotFrames;obj["fps"]=frameRate;obj["shutter"]=shutter;
        QSaveFile out(file);auto bytes=QJsonDocument(obj).toJson();
        forgeInfo->setText(out.open(QIODevice::WriteOnly) && out.write(bytes)==bytes.size() && out.commit()?"Scene saved":"Save failed");
    }),1);
    sectionTitle(l,"GEOMETRY");
    bindValue(l,"Stride",1,5,printStep,{},0)->row->setToolTip("Stride simplifies the density grid.");
    bindValue(l,"Shell",0,8,wall,{},0)->row->setToolTip("Grid layers to retain. Zero keeps a solid.");
    auto files=labelled(l,"Mesh");files->setSpacing(2);
    for(QString ext:QStringList{"OBJ","STL","GLB"})files->setStretchFactor(action(files,ext,[this,ext]{
        if(!field || preview || displayed!=epoch){forgeInfo->setText("Wait for a complete field.");return;}
        auto path=QFileDialog::getSaveFileName(this,"Export mesh","NUMINOSUM_SCULPTURE."+ext.toLower(),ext+" (*."+ext.toLower()+")");
        if(!path.isEmpty())meshExport(path);
    }),1);
    auto pts=labelled(l,"Points");pts->setSpacing(2);
    for(QString ext:QStringList{"PLY","CSV"})pts->setStretchFactor(action(pts,ext=="PLY"?"Point cloud":"Branch table",[this,ext]{
        if(ext=="CSV" && !growth){forgeInfo->setText("Choose a growth law in Genesis first.");return;}
        auto path=QFileDialog::getSaveFileName(this,"Export points","NUMINOSUM_"+QString(ext=="PLY"?"POINTS.ply":"BRANCHES.csv"),ext+" (*."+ext.toLower()+")");
        if(!path.isEmpty())pointExport(path);
    }),1);
    action(presetRow(l),"Inspect mesh edges",[this]{meshExport("");})->setToolTip("Count triangles and unpaired edges without writing a file");
    forgeInfo=info(l);
    l->addSpacing(8);
    notes(l,"Drop a NUMINOSUM print, scene or scout sheet here. Prints contain the active scene and its keys. Imported clouds require the original PLY.\n\n"
            "Shell is the number of grid layers to retain, with zero for a solid. World cuts apply. STL uses a 100 mm cube.\n\n"
            "PLY carries the uncut XYZ and color samples. The growth table includes parent and bridge indices. Edge pairing checks mesh topology. Verify scale, supports and wall clearance in the slicer.");
}
void ArchitectusStudio::meshExport(QString file){
    if(!field || preview || displayed!=epoch){forgeInfo->setText("No complete field");return;}
    Mesh mesh;mesh.extract(*field,canvas->finish,printStep,wall);
    if(mesh.indices.empty()){forgeInfo->setText("Empty surface. Lower the threshold or stride.");return;}
    QString result=QString("%1 triangles   ·   %2 edge defects").arg(mesh.indices.size()/3).arg(mesh.defects);
    if(!file.isEmpty()){
        QSaveFile out(file);
        if(out.open(QIODevice::WriteOnly) && mesh.write(out,QFileInfo(file).suffix().toLower()) && out.commit())result+="\nSaved "+QFileInfo(file).fileName();
        else result+="\nWrite failed";
    }
    forgeInfo->setText(result);
}
void ArchitectusStudio::pointExport(QString file){
    if(!points || preview || epoch!=displayed){forgeInfo->setText("No complete point cloud");return;}
    QSaveFile out(file);if(!out.open(QIODevice::WriteOnly)){forgeInfo->setText(out.errorString());return;}
    QTextStream text(&out);text.setRealNumberPrecision(9);
    if(file.endsWith(".csv",Qt::CaseInsensitive)){
        text<<"id,x,y,z,parent,bridge\n";
        int n=tree.roots+(int(tree.nodes.size())-tree.roots)*percent/100;
        for(int i=0;i<n;++i){
            auto v=tree.nodes[i];text<<i<<","<<v.x<<","<<v.y<<","<<v.z<<","<<v.parent<<","<<v.join<<"\n";
        }
    }else{
        text<<"ply\nformat ascii 1.0\nelement vertex "<<points->size()/3<<"\nproperty float x\nproperty float y\nproperty float z\nproperty uchar red\nproperty uchar green\nproperty uchar blue\nend_header\n";
        for(size_t j=0;j<points->size();j+=3){
            for(int k=0;k<3;++k)text<<(*points)[j+k]<<" ";
            for(int k=0;k<3;++k)text<<std::clamp(qRound((*tints)[j+k]*255),0,255)<<(k==2?"\n":" ");
        }
    }
    text.flush();forgeInfo->setText(text.status()==QTextStream::Ok && out.commit()?"Saved "+QFileInfo(file).fileName():"Write failed");
}
void ArchitectusStudio::loadCloud(QString file){
    forgeInfo->setText("Expected ASCII PLY with x y z first and up to 2 million vertices.");
    QFile in(file);
    if(!in.open(QIODevice::ReadOnly) || in.readLine(256).trimmed()!="ply" || in.readLine(256).trimmed()!="format ascii 1.0")return;
    int n=0;bool end=false,vertex=false;QList<QByteArray> props;
    for(int i=0;i<128;++i){
        auto line=in.readLine(512).simplified();
        if(line=="end_header"){end=true;break;}
        if(line.startsWith("element ")){vertex=line.startsWith("element vertex ");if(vertex)n=line.mid(15).toInt();}
        if(vertex && line.startsWith("property "))props<<line.split(' ').last();
    }
    if(!end || n<1 || n>2000000 || props.mid(0,3)!=QList<QByteArray>{"x","y","z"})return;
    bool colors=props.mid(3,3)==QList<QByteArray>{"red","green","blue"};
    auto p=std::make_shared<std::vector<float>>(),c=std::make_shared<std::vector<float>>();
    for(int i=0;i<n;++i){
        auto vals=in.readLine(4096).simplified().split(' ');if(vals.size()<(colors?6:3))return;
        for(int k=0;k<3;++k){
            bool ok=false;float v=vals[k].toFloat(&ok);if(!ok || !std::isfinite(v) || std::abs(v)>1e8f)return;
            p->push_back(v);c->push_back(colors?std::clamp(vals[k+3].toInt(),0,255)/255.f:.78f);
        }
    }
    auto vol=reconstruct(*p,144);if(!vol)return;
    playRoute(false);growthTimer.stop();growthPlay->setChecked(false);
    systems->setCurrentIndex(0);
    cloudPath=file;current.name=QFileInfo(file).baseName();source->setText(current.name);
    rawPts=p;rawColors=c;rawField=vol;growth=0;syncTools();layoutWorkspace();schedule();
    forgeInfo->setText(QString("Loaded %1 points").arg(n));
}
