//! Bounded bridge from asynchronous host workers to the single interpreter
//! owner. Producers await capacity; the owner can block with a timeout without
//! running inside a Tokio executor.

use std::collections::VecDeque;
use std::sync::{Arc, Condvar, Mutex, MutexGuard};
use std::time::Duration;
use tokio::sync::{OwnedSemaphorePermit, Semaphore};

use crate::execution::{HostEvent, HostEventPoll};

struct QueueState<T> {
    events: VecDeque<(T, OwnedSemaphorePermit)>,
    closed: bool,
}

struct QueueInner<T> {
    state: Mutex<QueueState<T>>,
    available: Condvar,
    capacity: Arc<Semaphore>,
}

/// Cloneable async producer for one single-consumer host-event queue.
pub struct HostEventSender<T> {
    inner: Arc<QueueInner<T>>,
}

impl<T> Clone for HostEventSender<T> {
    fn clone(&self) -> Self {
        Self {
            inner: self.inner.clone(),
        }
    }
}

/// Blocking, timeout-capable receiver owned by the interpreter thread.
pub struct HostEventReceiver<T> {
    inner: Arc<QueueInner<T>>,
}

pub enum Receive<T> {
    Event(T),
    TimedOut,
    Closed,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum InvalidCapacity {
    Zero,
    ExceedsSemaphoreLimit,
}

pub fn bounded<T: Send + 'static>(
    capacity: usize,
) -> Result<(HostEventSender<T>, HostEventReceiver<T>), InvalidCapacity> {
    if capacity == 0 {
        return Err(InvalidCapacity::Zero);
    }
    if capacity > Semaphore::MAX_PERMITS {
        return Err(InvalidCapacity::ExceedsSemaphoreLimit);
    }
    let inner = Arc::new(QueueInner {
        state: Mutex::new(QueueState {
            events: VecDeque::new(),
            closed: false,
        }),
        available: Condvar::new(),
        capacity: Arc::new(Semaphore::new(capacity)),
    });
    Ok((
        HostEventSender {
            inner: inner.clone(),
        },
        HostEventReceiver { inner },
    ))
}

impl<T: Send + 'static> HostEventSender<T> {
    /// Send an event, waiting asynchronously while the bounded queue is full.
    /// Returns the original value if the receiver has closed.
    pub async fn send(&self, event: T) -> Result<(), T> {
        let permit = match self.inner.capacity.clone().acquire_owned().await {
            Ok(permit) => permit,
            Err(_) => return Err(event),
        };
        let mut state = lock_recover(&self.inner.state);
        if state.closed {
            return Err(event);
        }
        state.events.push_back((event, permit));
        drop(state);
        self.inner.available.notify_one();
        Ok(())
    }

    /// Close the queue and wake the interpreter owner. Buffered events remain
    /// available and are drained before the receiver observes `Closed`.
    pub fn close(&self) {
        let mut state = lock_recover(&self.inner.state);
        if !state.closed {
            state.closed = true;
            self.inner.capacity.close();
            self.inner.available.notify_all();
        }
    }
}

impl<T: Send + 'static> HostEventReceiver<T> {
    /// Receive one event or return after `timeout`. A closed queue reports
    /// `Closed` only after every buffered event has been drained.
    pub fn receive_timeout(&self, timeout: Duration) -> Receive<T> {
        let started = std::time::Instant::now();
        let mut state = lock_recover(&self.inner.state);
        loop {
            if let Some((event, permit)) = state.events.pop_front() {
                drop(state);
                drop(permit);
                return Receive::Event(event);
            }
            if state.closed {
                return Receive::Closed;
            }
            let elapsed = started.elapsed();
            if elapsed >= timeout {
                return Receive::TimedOut;
            }
            let remaining = timeout.saturating_sub(elapsed);
            let (next, result) = self
                .inner
                .available
                .wait_timeout(state, remaining)
                .unwrap_or_else(std::sync::PoisonError::into_inner);
            state = next;
            if result.timed_out() && state.events.is_empty() && !state.closed {
                return Receive::TimedOut;
            }
        }
    }
}

impl HostEventReceiver<HostEvent> {
    /// Adapt queue outcomes to the interpreter host-event polling contract.
    pub fn poll_host_event(&self, timeout: Duration) -> HostEventPoll {
        match self.receive_timeout(timeout) {
            Receive::Event(event) => HostEventPoll::Event(event),
            Receive::TimedOut => HostEventPoll::TimedOut,
            Receive::Closed => HostEventPoll::Unavailable,
        }
    }
}

fn lock_recover<T>(mutex: &Mutex<T>) -> MutexGuard<'_, T> {
    mutex
        .lock()
        .unwrap_or_else(std::sync::PoisonError::into_inner)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[tokio::test]
    async fn producer_waits_for_capacity_and_receiver_releases_it() {
        crate::isolate_async_test!(
            producer_waits_for_capacity_and_receiver_releases_it,
            __isolated_body_producer_waits_for_capacity_and_receiver_releases_it
        );
    }

    #[allow(dead_code)]
    async fn __isolated_body_producer_waits_for_capacity_and_receiver_releases_it() {
        let (sender, receiver) = bounded(1).unwrap();
        sender.send(1).await.unwrap();
        let producer = sender.clone();
        let task = tokio::spawn(async move { producer.send(2).await });
        let dequeue_gate = Arc::new(std::sync::Barrier::new(2));
        let receiver_gate = dequeue_gate.clone();
        let receive = std::thread::spawn(move || {
            receiver_gate.wait();
            (
                receiver.receive_timeout(Duration::from_secs(1)),
                receiver.receive_timeout(Duration::from_secs(1)),
            )
        });
        tokio::task::yield_now().await;
        assert!(!task.is_finished());
        dequeue_gate.wait();
        assert_eq!(task.await.unwrap(), Ok(()));
        let (first, second) = receive.join().unwrap();
        assert!(matches!(first, Receive::Event(1)));
        assert!(matches!(second, Receive::Event(2)));
    }

    #[tokio::test]
    async fn close_drains_pending_events_and_rejects_waiting_senders() {
        crate::isolate_async_test!(
            close_drains_pending_events_and_rejects_waiting_senders,
            __isolated_body_close_drains_pending_events_and_rejects_waiting_senders
        );
    }

    #[allow(dead_code)]
    async fn __isolated_body_close_drains_pending_events_and_rejects_waiting_senders() {
        let (sender, receiver) = bounded(1).unwrap();
        sender.send(1).await.unwrap();
        let blocked_sender = sender.clone();
        let task = tokio::spawn(async move { blocked_sender.send(2).await });
        tokio::task::yield_now().await;
        sender.close();
        assert_eq!(task.await.unwrap(), Err(2));
        assert!(matches!(
            receiver.receive_timeout(Duration::ZERO),
            Receive::Event(1)
        ));
        assert!(matches!(
            receiver.receive_timeout(Duration::ZERO),
            Receive::Closed
        ));
    }

    #[tokio::test]
    async fn host_event_poll_maps_timeout_event_and_close() {
        crate::isolate_async_test!(
            host_event_poll_maps_timeout_event_and_close,
            __isolated_body_host_event_poll_maps_timeout_event_and_close
        );
    }

    #[allow(dead_code)]
    async fn __isolated_body_host_event_poll_maps_timeout_event_and_close() {
        let (sender, receiver) = bounded(2).unwrap();
        assert!(matches!(
            receiver.poll_host_event(Duration::ZERO),
            HostEventPoll::TimedOut
        ));
        assert!(
            sender
                .send(HostEvent::CallbackRelease(
                    crate::execution::HostCallbackHandle(9),
                ))
                .await
                .is_ok()
        );
        assert!(matches!(
            receiver.poll_host_event(Duration::ZERO),
            HostEventPoll::Event(HostEvent::CallbackRelease(
                crate::execution::HostCallbackHandle(9)
            ))
        ));
        sender.close();
        assert!(matches!(
            receiver.poll_host_event(Duration::ZERO),
            HostEventPoll::Unavailable
        ));
    }

    #[test]
    fn zero_capacity_is_rejected() {
        crate::isolate_test!(
            zero_capacity_is_rejected,
            __isolated_body_zero_capacity_is_rejected
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_zero_capacity_is_rejected() {
        assert_eq!(bounded::<u8>(0).err(), Some(InvalidCapacity::Zero));
    }
}
