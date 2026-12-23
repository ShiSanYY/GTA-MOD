//! A grant is valid for exactly one native lockpick session at one original door.
//! No production adapter is registered until the game supplies all these fields.
#[derive(Copy,Clone,Debug,PartialEq,Eq)]
pub struct Key {
    pub door:u64, pub entity:u64, pub actor:u64, pub world:u64,
}
#[derive(Copy,Clone)]
pub struct View {
    pub key:Key, pub distance:f32, pub build:u32,
    pub real_interior:bool, pub free_roam:bool, pub mission_owner:bool,
    pub originally_locked:bool, pub occupied_slot:bool, pub interactive:bool,
}
impl View {
    fn eligible(self)->bool {
        self.build==1794606036 && self.key.door!=0 && self.key.entity!=0
        && self.key.actor!=0 && self.key.world!=0 && self.real_interior
        && self.free_roam && !self.mission_owner && self.originally_locked
        && !self.occupied_slot && self.interactive && (0.0..=2.0).contains(&self.distance)
    }
}
#[derive(Copy,Clone,Debug,PartialEq,Eq)]
pub enum Outcome { Running, Cancelled, Failed, Won }
#[derive(Copy,Clone,Debug,PartialEq,Eq)]
pub struct Session {pub key:Key,pub id:u64}
pub trait NativePick {
    fn begin(&mut self, door:Key)->Option<Session>;
    fn read(&mut self, session:Session)->Option<(Session,Outcome)>;
    fn cancel(&mut self, session:Session);
}
#[derive(Default)]
pub struct Gate { pending:Option<Session> }
impl Gate {
    pub fn reset(&mut self,n:&mut impl NativePick) {
        if let Some(s)=self.pending.take(){ n.cancel(s); }
    }
    // A press can only start the minigame. There is no elapsed-time unlock.
    pub fn step(&mut self,view:View,pressed:bool,n:&mut impl NativePick)->Option<Key> {
        if !view.eligible(){self.reset(n);return None;}
        if let Some(s)=self.pending {
            if view.key!=s.key {self.reset(n);return None;}
            match n.read(s) {
                Some((r,Outcome::Running)) if r==s=>(),
                Some((r,Outcome::Won)) if r==s=>{self.pending=None;return Some(s.key);}
                _=>self.reset(n)
            }
        } else if pressed {
            if let Some(s)=n.begin(view.key) {
                if s.id!=0 && s.key==view.key {self.pending=Some(s)} else {n.cancel(s)}
            }
        }
        None
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    struct Mock(Option<Outcome>,bool,u32);
    impl NativePick for Mock {
        fn begin(&mut self,key:Key)->Option<Session>{self.2+=1;self.0.map(|_|Session{key,id:33})}
        fn read(&mut self,mut s:Session)->Option<(Session,Outcome)>{if self.1{s.id+=1};self.0.map(|r|(s,r))}
        fn cancel(&mut self,_:Session){self.2+=10}
    }
    fn view()->View {View{key:Key{door:1,actor:2,entity:3,world:4},distance:1.5,
        build:1794606036,real_interior:true,free_roam:true,mission_owner:false,
        originally_locked:true,occupied_slot:false,interactive:true}}
    #[test] fn no_automatic_open_or_timed_grant(){
        let mut g=Gate::default();let mut n=Mock(Some(Outcome::Running),false,0);
        for _ in 0..600 {assert!(g.step(view(),false,&mut n).is_none())}
        assert_eq!(n.2,0);
        for _ in 0..600 {assert!(g.step(view(),true,&mut n).is_none())}
        assert_eq!(n.2,1);
        n.0=Some(Outcome::Won);assert_eq!(g.step(view(),false,&mut n),Some(view().key));
        assert!(g.step(view(),false,&mut n).is_none());
    }
    #[test] fn reject_wrong_door_story_transition_or_invalid_actor(){
        for i in 0..14 {
            let mut g=Gate::default();let mut n=Mock(Some(Outcome::Won),false,0);
            let mut v=view();g.step(v,true,&mut n);
            match i {0=>v.key.door+=1,1=>v.key.actor+=1,2=>v.key.entity+=1,3=>v.key.world+=1,
                4=>v.free_roam=false,5=>v.mission_owner=true,6=>v.distance=3.,7=>v.distance=f32::NAN,
                8=>v.real_interior=false,9=>v.originally_locked=false,10=>v.occupied_slot=true,
                11=>v.interactive=false,12=>v.build=0,_=>n.1=true}
            assert_eq!(g.step(v,false,&mut n),None);assert_eq!(n.2,11);
            assert_eq!(g.step(view(),false,&mut n),None);
        }
    }
    #[test] fn missing_unsuccessful_and_cancelled_results(){
        for r in [None,Some(Outcome::Cancelled),Some(Outcome::Failed)] {
            let mut g=Gate::default();let mut n=Mock(r,false,0);
            assert_eq!(g.step(view(),true,&mut n),None);assert_eq!(g.step(view(),false,&mut n),None);
            n.0=Some(Outcome::Won);assert_eq!(g.step(view(),false,&mut n),None);
        }
    }
    #[test] fn vanilla_shell_and_mission_doors_do_not_start(){
        let v=view();let mut g=Gate::default();let mut n=Mock(Some(Outcome::Won),false,0);
        for invalid in [View{originally_locked:false,..v},View{real_interior:false,..v},View{mission_owner:true,..v}]{
            assert_eq!(g.step(invalid,true,&mut n),None);
        }
        assert_eq!(n.2,0);
        g.step(v,true,&mut n);g.reset(&mut n);assert_eq!(g.step(v,false,&mut n),None);
    }
}
