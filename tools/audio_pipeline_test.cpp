#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>
#include <QImage>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <algorithm>
#include "ffmpeg/DecoderThread.h"
#include "ffmpeg/AudioRing.h"
int main(int argc,char**argv){
 QCoreApplication app(argc,argv);
 if(argc<2)return 2;
 const double wallSeconds=argc>2?std::atof(argv[2]):3.0;
 const std::vector<double> rates=argc>3?std::vector<double>{std::atof(argv[3])}:std::vector<double>{0.1,0.5,1.0,2.0,4.0,16.0};
 const double seek=argc>4?std::atof(argv[4]):0.0;
 bool all=true;
 for(double rate:rates){
  AudioRing ring(48000*4*20);DecoderThread d;d.setAudioRing(&ring);d.setAudioEnabled(true);
  QString e;if(!d.open(QString::fromLocal8Bit(argv[1]),&e)){fprintf(stderr,"Open failed\n");return 2;}
  d.setRate(rate);d.start();if(seek>0)d.requestSeek(seek);d.setPaused(false);
  QElapsedTimer t;t.start();bool started=false;uint64_t gen=0;int64_t next=0;size_t missing=0,requested=0;
  const auto limit=static_cast<int64_t>((d.duration()-seek)/rate*48000)-2400;
  const double wallMax=std::min(wallSeconds,(d.duration()-seek)/rate+0.8);
  while(t.elapsed()<wallMax*1000 && !d.hasEnded()){
    QImage img;double pts;d.popFrameIfReady(d.position(),img,pts);
    const auto c=d.audioPlayback();
    if(c.playing){
      if(!started||gen!=c.generation){started=true;gen=c.generation;next=c.frame;}
      const auto until=c.frame+1440;
      if(until>next){
       const auto start=std::max<int64_t>(0,next),end=std::min<int64_t>(until,limit);
       std::vector<uint8_t> bytes(static_cast<size_t>(until-next)*4);
       const auto got=ring.render(bytes.data(),bytes.size(),next*4,gen);
       if(start==next&&end==until){requested+=bytes.size();missing+=bytes.size()-got;}
       next=until;
      }
    }
    QThread::msleep(2);
  }
  d.setPaused(true);d.closeMedia();
  double gap=requested?100.0*missing/requested:100;
  printf("%.1fx, seek %.2fs: requested=%zu missing=%zu (%.2f%%)\n",rate,seek,requested,missing,gap);fflush(stdout);
  if(gap>3.0)all=false;
 }
 // Stale-generation reads must not consume PCM from a newer seek.
 AudioRing ring(64);
 ring.reset(7);
 uint8_t sample[8]={1,2,3,4,5,6,7,8}, output[16]={};
 all &= ring.push(sample,8,4)==8;
 all &= ring.render(output,16,0,6)==0 && ring.readable()==8;
 all &= ring.render(output,16,0,7)==8 && output[4]==1 && output[11]==8 && ring.readable()==0;
 printf("PCM pipeline and generation isolation: %s\n",all?"PASS":"FAIL");
 return all?0:1;
}
